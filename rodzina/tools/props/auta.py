"""Samochody z lat 30.: karoserie z gładkich powierzchni (przekroje i obrysy), z cieniem zapieczonym w wierzchołkach.
python3 -I auta.py [podglad NAZWA...] -> ../../assets/props/auta.bin; nazwa + '_L' = wersja uproszczona na dal.
Barwę i materiał nadaje gra według numeru części (SLOT), więc jedna siatka służy wszystkim kolorom. Przód = +x, 1 jednostka = 1.9 m."""
import os
import struct
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kokpit as KP  # noqa: E402  szczegółowe kokpity (D_...)
import wnetrza as WN  # noqa: E402  wystrój każdego modelu
OUT = os.path.join(HERE, '..', '..', 'assets', 'props', 'auta.bin')
LAK, BLO, CHR, SZY, GUM, CIE, WNE, REF, TYL, DRE, BIA, DAC, KLO, CZE, TAP, ZEG = range(16)
# ruchome części (górne 4 bity numeru materiału): gra rysuje je osobno, gdy coś jest otwarte, urwane albo stłuczone
MLE, MPR, DLE, DPR, KLA, SIL, SCH, ZPR, ZTY, GPR, GLE, GPB, GTY, KL2, WLE = range(1, 16)
# maska lewa/prawa, drzwi lewe/prawe, klapa bagażnika, silnik, schowek, zderzak przód/tył, szyba przednia, boczne lewe/prawe, tylna, drugie skrzydło tylnych drzwi, klapka wlewu paliwa
EB, ECH, EG, EM, EA, ER, EX, ED, EI, EZ = 1, 2, 4, 5, 6, 7, 8, 9, 10, 11  # materiały silnika: czerń, chrom, guma, mosiądz, aluminium, czerwień, rdza, brud, żeliwo, emalia
# lakier, błotniki, chrom, szyby, guma, cień (podwozie), wnętrze (skóra), reflektor, światło tylne, drewno, biel, dach, klosz taxi, czerwona lampa, sukno wnętrza, tarcze zegarów


class Car:
    def __init__(self, q):
        self.q, self.P, self.N, self.F, self.S, self.n, self.part = q, [], [], [], [], 0, 0; self.skala = 1.0; self.mrok = []; self.nm = ''

    def on(self, part):
        """with c.on(DLE): ... — wszystko w środku należy do tej części"""
        c = self

        class Ctx:
            def __enter__(s): s.o, c.part = c.part, part
            def __exit__(s, *a): c.part = s.o
        return Ctx()

    def add(self, P, N, F, slot):
        P, N, F = np.asarray(P, float).reshape(-1, 3), np.asarray(N, float).reshape(-1, 3), np.asarray(F)
        self.P.append(P); self.N.append(N); self.F.append(F + self.n); self.S.append(np.full(len(P), slot + 16 * self.part)); self.n += len(P)

    def surf(self, G, slot, flip=False, wrap=False, N=None, parts=None):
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
        if parts is None: self.add(G, N, F[ok], slot); return
        w = np.tile(np.asarray(parts).ravel(), 2)  # numer części dla każdego pola siatki
        for k in np.unique(w):
            with self.on(int(k)): self.add(G, N, F[ok & (w == k)], slot)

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
    def __init__(s, x0, x1, hw, ybot, belt, sh, top, wins, rr=0.13, rf=0.034, tuck=0.035, lean=0.6, cap=0.14, wind=None, rear=0.17, door=None, back=None, leanr=0.9, warp=None, wood=None, szyba=None, lid=None):
        wind = hw - rf - 0.009 if wind is None else wind  # szyba prawie na całą szerokość: cienkie słupki
        s.__dict__.update(locals()); s.hp = lambda y: np.interp(y, [ybot, ybot + (belt - ybot) * 0.65, belt, sh], [tuck, 0.004, 0.0, 0.026]); s.wp = warp or (lambda G: G)

    def outline(s, d, U):
        """punkty obrysu (połowa +z: od środka przodu, przez bok, do środka tyłu) dla wsunięcia d"""
        hw = s.hw - d; x0, x1 = s.x0 + d * s.leanr, s.x1 - d * s.lean; rf, rr = max(s.rf - d * 0.4, 0.004), max(s.rr - d * 0.5, 0.004); rf, rr = min(rf, hw), min(rr, hw); o = []
        for kind, v in U:
            if kind == 'f': o.append((x1, v * (hw - rf)))
            elif kind == 'cf': a = v * np.pi / 2; o.append((x1 - rf + rf * np.cos(a), hw - rf + rf * np.sin(a)))
            elif kind == 's': o.append((min(max(v, x0 + rr), x1 - rf), hw))
            elif kind == 'cr': a = v * np.pi / 2; o.append((x0 + rr - rr * np.sin(a), hw - rr + rr * np.cos(a)))
            else: o.append((x0, v * (hw - rr)))
        return np.array(o)

    def build(s, c, slot=LAK, roof=None, inner=True):
        q = c.q; nc = 5 if q else 2; hw = s.hw; wf, wr = s.wind / (hw - s.rf), s.rear / (hw - s.rr)
        U = [('f', 0), ('f', wf * 0.5), ('f', wf), ('f', 1)] + [('cf', k / nc) for k in range(1, nc)]; xs = [s.x1 - s.rf]; dr = s.door if q else None; bk = s.back if q else None
        for a, b in list(s.wins) + ([dr[:2]] if dr else []): xs += [b, a]
        xs = sorted(xs + [s.x0 + s.rr], reverse=True); fine = []; assert len(set(xs)) == len(xs)
        for a, b in zip(xs[:-1], xs[1:]): m = max(1, int(np.ceil(abs(a - b) / 0.16))) if q else 1; fine += list(np.linspace(a, b, m + 1)[:-1])
        fine.append(xs[-1]); U += [('s', v) for v in fine] + [('cr', k / nc) for k in range(1, nc)] + [('r', 1), ('r', wr)] + [('r', wr * 0.5), ('r', 0)]
        ys = (([s.ybot] + list(np.linspace((dr or [0, 0, bk])[2], s.belt, 5))) if dr or bk else list(np.linspace(s.ybot, s.belt, 6 if q else 3))) + [s.belt + 0.012, s.sh - 0.012, s.sh]; ds = [float(s.hp(y)) for y in ys]; T = np.linspace(0, 1, 9 if q else 4)[1:]
        for t in T: ds.append(0.026 + t ** 1.35 * (hw - 0.027)); ys.append(s.sh + (s.top - s.sh) * (1 - (1 - min(1, (ds[-1] - 0.026) / s.cap)) ** 2.4) ** 0.5 * 0.94 + (s.top - s.sh) * 0.06 * t)
        G = s.wp(np.stack([np.c_[o[:, 0], np.full(len(o), y), o[:, 1]] for y, o in ((y, s.outline(d, U)) for y, d in zip(ys, ds))])); nv0 = 6 if q else 3; v0, v1 = nv0, nv0 + 1  # wiersze okna
        kinds = [k for k, _ in U]; sp = [(i, i + 1) for i in range(len(U) - 1)]; isw = np.zeros(len(sp), int)
        for i, (a, b) in enumerate(sp):
            if s.wind and kinds[a] == 'f' and U[b][1] <= wf + 1e-6 and kinds[b] == 'f': isw[i] = 1
            if s.rear and not s.szyba and kinds[b] == 'r' and kinds[a] == 'r' and U[a][1] <= wr + 1e-6: isw[i] = 2
            if kinds[a] == 's' and kinds[b] == 's':
                m = (U[a][1] + U[b][1]) / 2
                for k, (l, r) in enumerate(s.wins):
                    if l < m < r: isw[i] = 3 + k
        dcol = np.array([bool(dr) and kinds[a] == 's' and kinds[b] == 's' and dr[0] < (U[a][1] + U[b][1]) / 2 < dr[1] for a, b in sp]); bcol = np.array([bool(bk) and kinds[a] == 'r' and kinds[b] == 'r' for a, b in sp])
        for sd in (1, -1):
            H = G * [1, 1, sd]; du, dv = np.gradient(H, axis=0), np.gradient(H, axis=1); N = np.cross(du, dv) * sd; N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12); N[-1] = [0, 1, 0]
            N[:, 0, 2] = 0; N[:, -1, 2] = 0; N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)  # szew na osi symetrii
            if (N[2, len(U) // 2] * [0, 0, sd]).sum() < 0: N = -N
            n, m = H.shape[:2]; F = {}; rj = lambda j: kinds[j] == 'r' and kinds[j + 1] == 'r'; gl = lambda i, j: (i == v0 and isw[j]) or (q and s.szyba and s.szyba[0] <= i < s.szyba[1] and rj(j) and U[j][1] <= wr + 1e-6)  # otwory na szyby
            pt = lambda i, j: KLA if q and s.lid and s.lid[0] <= i < s.lid[1] and rj(j) else 0 if not 1 <= i <= v1 else (DPR if sd > 0 else DLE) if dcol[j] else (KL2 if sd > 0 else KLA) if bcol[j] else 0
            for i in range(n - 1):
                for j in range(m - 1):
                    if gl(i, j): continue
                    k = i * m + j; F.setdefault((pt(i, j), roof if roof is not None and i > v1 + (3 if q else 1) else s.wood if s.wood is not None and kinds[j] not in ('f', 'cf') and kinds[j + 1] not in ('f', 'cf') else slot), []).extend([[k, k + m, k + m + 1], [k, k + m + 1, k + 1]])
            for (pn, sl), f in F.items():
                f = np.array(f); A = H.reshape(-1, 3)[f]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); keep = np.linalg.norm(g, axis=1) > 1e-10; w = (g * N.reshape(-1, 3)[f].mean(1)).sum(1) < 0; f[w] = f[w][:, ::-1]; 
                with c.on(pn): c.add(H, N, f[keep], sl)
            if inner:  # druga strona ścian: sukno (w wozach roboczych goła blacha) od progu po podsufitkę, z otworami na okna
                I = H - N * 0.013
                for pn in sorted({pt(i, j) for i in range(n - 1) for j in range(m - 1)}):
                    f = np.array([t for i in range(n - 1) for j in range(m - 1) if not gl(i, j) and pt(i, j) == pn for t in ([i * m + j, i * m + j + m, i * m + j + m + 1], [i * m + j, i * m + j + m + 1, i * m + j + 1])]); A = I.reshape(-1, 3)[f]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); keep = np.linalg.norm(g, axis=1) > 1e-10; w = (g * N.reshape(-1, 3)[f].mean(1)).sum(1) > 0; f[w] = f[w][:, ::-1]
                    with c.on(pn): c.add(I, -N, f[keep], WN.W.get(c.nm, {}).get('sciany', TAP))
                if q and (s.szyba or s.lid):  # szyba na skosie i brzegi klapy
                    for (ia, ib), cond, pn in ([(s.szyba, lambda j: rj(j) and U[j][1] <= wr + 1e-6, GTY)] if s.szyba else []) + ([(s.lid, rj, KLA)] if s.lid else []):
                        js = [j for j in range(m - 1) if cond(j)]; a, b = js[0], js[-1] + 1; lp = [(ia, j) for j in range(a, b + 1)] + [(i, b) for i in range(ia + 1, ib + 1)] + [(ib, j) for j in range(b - 1, a - 1, -1)] + [(i, a) for i in range(ib - 1, ia - 1, -1)]; lp = [t for t in lp]
                        if pn == GTY:
                            R, M = H[ia:ib + 1, a:b + 1], N[ia:ib + 1, a:b + 1]; g = np.cross(R[1, 0] - R[0, 0], R[0, 1] - R[0, 0])
                            with c.on(GTY): c.surf(R - M * 0.008, SZY, flip=(g * M[0, 0]).sum() < 0, N=None)
                        for pw in ((0,) if pn == GTY else (0, KLA)):
                            with c.on(pw):
                                for q0, q1 in zip(lp[:-1], lp[1:]):
                                    if np.linalg.norm(H[q0] - H[q1]) > 1e-6 and max(abs(H[q0][2]), abs(H[q1][2])) > 1e-6: c.both(np.array([[H[q0], H[q1]], [I[q0], I[q1]]]), CHR if pn == GTY else CIE)
                        if pn == KLA: s.klapa_ = (float(H[ib, -1, 0]), float(H[ib, -1, 1]), float(H[ia, -1, 0]), float(abs(H[ia, a, 2])))
                for cols, pn in ((dcol, DPR if sd > 0 else DLE), (bcol, KL2 if sd > 0 else KLA)):  # grubość drzwi i framugi
                    js = np.flatnonzero(cols)
                    if not len(js): continue
                    a, b = js[0], js[-1] + 1; lp = [(1, j) for j in range(a, b + 1)] + [(i, b) for i in range(2, v1 + 2)] + [(v1 + 1, j) for j in range(b - 1, a - 1, -1)] + [(i, a) for i in range(v1, 0, -1)]
                    for pw in (0, pn):
                        with c.on(pw):
                            for q0, q1 in zip(lp[:-1], lp[1:]):
                                if np.linalg.norm(H[q0] - H[q1]) > 1e-6: c.quad(H[q0], H[q1], I[q1], I[q0], CIE); c.quad(I[q0], I[q1], H[q1], H[q0], CIE)
            for w in sorted(set(isw) - {0}):  # szyby cofnięte za ramkę
                js = np.flatnonzero(isw == w); a, b = js[0], js[-1] + 1; R = H[v0:v1 + 1, a:b + 1]; M = N[v0:v1 + 1, a:b + 1]; I = R - M * 0.011; f = []; k = b - a + 1
                for j in range(k - 1): f += [[j, j + k, j + k + 1], [j, j + k + 1, j + 1]]
                f = np.array(f); A = I.reshape(-1, 3)[f]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); w2 = (g * M.reshape(-1, 3)[f].mean(1)).sum(1) < 0; f[w2] = f[w2][:, ::-1]; dp = pt(v0, a)
                with c.on(GPR if w == 1 else dp or GTY if w == 2 else dp or (GPB if sd > 0 else GLE)): c.add(I, M, f, SZY)
                loop = [(0, j) for j in range(k)] + ([(1, k - 1)] if not (w == 2) else []); loop2 = [(1, j) for j in range(k - 1, -1, -1)] + ([(0, 0)] if not (w == 1) else [])
                with c.on(dp):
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
                G = np.stack([np.stack([x + e * dx, y + e * dy, np.array([s.z(v) for v in y + e * dy]) + off], -1) for e in (-1, 1)]); G = s.wp(G) * [1, 1, sd]; g = np.cross(G[1, 0] - G[0, 0], G[0, 1] - G[0, 0]); c.surf(G, slot, flip=g[2] * sd < 0)

    def band(s, c, y0, y1, slot, off=0.005, d=0.0):
        """listwa dookoła nadwozia (na drzwiach należy do drzwi)"""
        nc = 5 if c.q else 2; dr = s.door if c.q and s.door and s.door[2] < y0 < s.sh else None; bk = c.q and s.back and s.back < y0 < s.sh; sx = [s.x1 - s.rf] + ([dr[1], dr[0]] if dr else []) + [s.x0 + s.rr]
        U = [('f', 0), ('f', 1)] + [('cf', k / nc) for k in range(1, nc)] + [('s', v) for v in sx] + [('cr', k / nc) for k in range(1, nc)] + [('r', 1), ('r', 0)]; m = len(U) - 1; jd = nc + 2
        rows = [(y0, 0.0), (y0 + 0.002, -off), (y1 - 0.002, -off), (y1, 0.0)]; G = np.stack([np.c_[o[:, 0], np.full(len(o), y), o[:, 1]] for y, o in ((y, s.outline(float(s.hp(y)) + e, U)) for y, e in rows)])
        for sd in (1, -1):
            pt = np.zeros((3, m), int)
            if dr: pt[:, jd] = DPR if sd > 0 else DLE
            if bk: pt[:, -1] = KL2 if sd > 0 else KLA
            c.surf(s.wp(G) * [1, 1, sd], slot, flip=sd < 0, parts=pt)


def hood(c, xa, xb, ha, hb, ya, yb, y0=0.20, louvers=True, odkryta=False):
    """maska od kabiny (xa) do chłodnicy (xb): półszerokości ha -> hb, wysokości ya -> yb"""
    n = 10 if c.q else 4; T = np.linspace(0, 1, n); S = np.linspace(0, 1, 9 if c.q else 4); rows = []
    for t in T:
        h = ha + (hb - ha) * t ** 0.9; yt = ya + (yb - ya) * t; r = 0.085; row = [(h * 0.97, y0)] + [(h, y0 + (yt - r - y0) * k) for k in (0.35, 1.0)]
        for a in S[1:]: th = a * np.pi / 2; row.append((h * np.cos(th) ** 0.75 if a < 1 else 0, yt - r + r * np.sin(th) ** 0.9))
        rows.append([(xa + (xb - xa) * t, y, z) for z, y in row])
    G = np.array(rows); G0 = G; G = G[:, 2:] if odkryta else G  # odkryta: bez bocznych blach, silnik na widoku
    for sd in (1, -1):
        with c.on(MPR if sd > 0 else MLE):
            c.surf(G * [1, 1, sd], LAK, flip=sd < 0)
            if c.q: I = G.copy(); I[..., 2] = np.maximum(I[..., 2] - 0.006, 0); I[..., 1] -= 0.006 * (np.linspace(0, 1, G.shape[1]) ** 2); c.surf(I * [1, 1, sd], CIE, flip=sd > 0)
    G = G0; e = np.r_[G[0], G[0][::-1] * [1, 1, -1]] + [0.001, 0, 0]; m = np.tile([xa + 0.001, y0, 0.0], (len(e), 1)); c.both(np.stack([m, e]), LAK)  # gródź: zza szyby nie widać wnętrza maski
    if not c.q: return
    c.tube([(xa, ya + 0.001, 0), (xb, yb + 0.001, 0)], 0.0035, CHR, 6)
    if odkryta: return
    if louvers:
        L = xb - xa
        for k in range(15):
            t = 0.16 + 0.70 * k / 14; x = xa + L * t; h = ha + (hb - ha) * t ** 0.9; s = (hb - ha) / L; yt = ya + (yb - ya) * t
            for sd in (1, -1):
                c.part = MPR if sd > 0 else MLE; y0_, y1_ = y0 + 0.09, yt - 0.115; p = lambda dx, y, o: (x + dx, y, sd * (h + s * dx + o)); a, b, d, e = p(-0.008, y0_, 0.0005), p(0.006, y0_, 0.0075), p(0.006, y1_, 0.0075), p(-0.008, y1_, 0.0005)
                c.quad(*((a, b, d, e) if sd > 0 else (b, a, e, d)), LAK); a, b, d, e = p(0.006, y0_, 0.0075), p(0.0065, y0_, 0.0), p(0.0065, y1_, 0.0), p(0.006, y1_, 0.0075); c.quad(*((a, b, d, e) if sd > 0 else (b, a, e, d)), CIE)
    c.part = 0
    for x, w in ((xa + 0.004, 0.004),):
        t = (x - xa) / (xb - xa); c.part = MPR; c.both(np.stack([(G[0] + (G[1] - G[0]) * t * (n - 1)) * [1, 1, 1] + [e, 0.0012, 0.0012] for e in (-w, w)]), CIE); c.part = MLE; c.both(np.stack([(G[0] + (G[1] - G[0]) * t * (n - 1)) * [1, 1, -1] + [e, 0.0012, -0.0012] for e in (-w, w)]), CIE); c.part = 0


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


def dziob(c, x, h, y0, y1, dl=0.165):
    """opływowy przód: obła bryła przedłużająca maskę, z poziomymi chromowanymi żebrami"""
    r = 0.085; cy = y0 + (y1 - y0) * 0.42; S = np.linspace(0, 1, 9 if c.q else 4); row = [(h * 0.97, y0)] + [(h, y0 + (y1 - r - y0) * k) for k in (0.35, 1.0)] + [(h * np.cos(a * np.pi / 2) ** 0.75 if a < 1 else 0, y1 - r + r * np.sin(a * np.pi / 2) ** 0.9) for a in S[1:]]
    row = np.array([(0.0, y0)] + row); T = np.linspace(0, np.pi / 2, 12 if c.q else 4); ks = np.cos(T) ** 0.72; ks[-1] = 0; G = np.array([[(x + dl * np.sin(t), cy + (y - cy) * k, z * k) for z, y in row] for t, k in zip(T, ks)])
    for sd in (1, -1): c.surf(G * [1, 1, sd], LAK, flip=sd < 0)
    if not c.q: return
    an = np.arctan2(row[:, 1] - cy, row[:, 0]); rad = np.hypot(row[:, 1] - cy, row[:, 0])
    def px(z, y): k = np.hypot(z, y - cy) / np.interp(np.arctan2(y - cy, abs(z)), an, rad); return x + dl * np.sqrt(max(0, 1 - min(1, k ** (1 / 0.72)) ** 2))
    for i in range(11):
        y = y0 + 0.045 + (y1 - y0 - 0.075) * i / 10; zm = h * (0.80 - 0.30 * abs(i / 10 - 0.42)); zz = np.linspace(-zm, zm, 19); c.tube([(px(z, y) + 0.003, y, z) for z in zz], np.r_[0.002, np.full(17, 0.0048), 0.002], CHR, 6)
    yy = np.linspace(y0 + 0.03, y1 - 0.004, 12); c.tube([(px(0, y) + 0.006, y, 0) for y in yy], 0.0065, CHR, 8)
    G = np.array([[(x + 0.05 - 0.20 * t, y1 + 0.004 + 0.034 * np.sin(t * np.pi) ** 0.8 * k, 0.004 * (1 - k)) for k in (0.0, 0.5, 1.0)] for t in np.linspace(0, 1, 10)]); c.both(G, CHR); c.both(G * [1, 1, -1], CHR)  # płetwa na masce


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


def lamps(c, x, y, z, r=0.064, bar=True, slot=CHR, noga=True):
    for sd in (1, -1):
        c.lathe([(-0.115, 0.001), (-0.108, r * 0.30), (-0.085, r * 0.62), (-0.05, r * 0.88), (-0.012, r * 0.99), (0.0, r), (0.010, r * 1.06), (0.018, r * 1.02), (0.020, r * 0.93)] if slot == CHR else [(-0.30, 0.001), (-0.25, r * 0.30), (-0.16, r * 0.72), (-0.07, r * 0.98), (0.0, r)], slot, (x, y, sd * z), 'x', 24)
        if slot != CHR: c.lathe([(-0.004, r * 1.01), (0.008, r * 1.06), (0.018, r * 1.02), (0.020, r * 0.93)], CHR, (x, y, sd * z), 'x', 24)
        c.lathe([(0.0185, r * 0.965), (0.022, r * 0.70), (0.026, r * 0.35), (0.027, 0.001)], REF, (x, y, sd * z), 'x', 24)
        if noga: c.tube([(x - 0.05, y - r * 0.8, sd * z), (x - 0.055, y - 0.17, sd * (z + 0.01))], 0.009, CHR, 8)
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


def tyre(c, o, r, ax='z', w=0.05, wire=True, white=True, spokes=26, drewno=False):
    """koło: opona z bieżnikiem i białym bokiem, obręcz, szprychy druciane, kołpak"""
    lo = c.q
    prof = [(-w * 0.70, 0.66), (-w * 0.86, 0.72), (-w, 0.82), (-w * 0.94, 0.92), (-w * 0.72, 0.985), (-w * 0.35, 1.0), (w * 0.35, 1.0), (w * 0.72, 0.985), (w * 0.94, 0.92), (w, 0.82), (w * 0.86, 0.72), (w * 0.70, 0.66)]
    c.lathe([(a, b * r) for a, b in prof], GUM, o, ax, 34)
    for s in (1, -1):
        def P(pr): return [(s * a, b * r) for a, b in (pr if s > 0 else pr[::-1])]
        if white: c.lathe(P([(w * 1.012, 0.845), (w * 1.005, 0.80), (w * 0.88, 0.715)]), BIA, o, ax, 34, out=s)
        c.lathe(P([(w * 0.72, 0.68), (w * 0.80, 0.655), (w * 0.74, 0.63), (w * 0.42, 0.60), (w * 0.25, 0.60)]), CHR if wire and not drewno else BLO, o, ax, 30, out=s)
        c.lathe(P([(w * 0.74, 0.17), (w * 0.95, 0.165), (w * 1.12, 0.13), (w * 1.20, 0.06), (w * 1.21, 0.001)]), CHR, o, ax, 18, out=s)
        if drewno and lo:
            if s > 0:
                for k in range(12):
                    a = np.pi * 2 * k / 12; d = np.array([np.cos(a), np.sin(a), 0]) if ax == 'z' else np.array([0, np.cos(a), np.sin(a)]); c.tube([np.array(o) + d * r * t for t in (0.14, 0.34, 0.50, 0.62)], [0.0125, 0.0100, 0.0092, 0.0125], DRE, 8)
            continue
        if not lo or not wire: c.lathe(P([(w * 0.30, 0.61), (w * 0.52, 0.45), (w * 0.62, 0.28), (w * 0.80, 0.15)]), BLO if not wire else CIE, o, ax, 24, out=s)
        elif wire:
            for k in range(spokes):
                a = 2 * np.pi * k / spokes; b = a + (0.32 if k % 2 else -0.32); p0, p1 = np.array([np.cos(a) * 0.15 * r, np.sin(a) * 0.15 * r, s * w * 0.72]), np.array([np.cos(b) * 0.61 * r, np.sin(b) * 0.61 * r, s * w * (0.10 if k % 2 else 0.34)])
                if ax == 'x': p0, p1 = p0[[2, 0, 1]], p1[[2, 0, 1]]
                d = p1 - p0; d /= np.linalg.norm(d); up = np.array([0, 0, 1.0]) if ax == 'z' else np.array([1.0, 0, 0]); q = np.cross(d, up) * 0.0022; v = up * 0.0022 * s
                for e, g in ((q, v), (-q, v)):  # szprycha o przekroju trójkąta
                    A = [p0 + e, p1 + e, p1 + g, p0 + g]; A = [np.array(o) + t for t in A]; n = np.cross(A[1] - A[0], A[3] - A[0]); c.quad(*(A if (n * v).sum() > 0 else A[::-1]), CHR)
    if wire and lo and not drewno: c.lathe([(-w * 0.70, r * 0.155), (w * 0.70, r * 0.155)], CIE, o, ax, 16)
    if wire and lo and not drewno: [c.lathe([(e * 0.004, r * 0.42), (e * 0.004, r * 0.16)], CIE, o, ax, 24, out=e) for e in (1, -1)]


def base(c, L, W, wr, wf, wrx, cab, hoodx, xr, hr, yh=0.575, yr=0.555, rear=True, side_spare=False, nos=False, fartuch=False, zebra=True):
    """wspólny przód i spód: maska, chłodnica, błotniki, stopnie, lampy, zderzaki"""
    hood(c, cab.x1 - 0.004, xr, cab.hw - 0.012, hr, yh, yr, louvers=zebra); silnik(c, cab.x1 - 0.004, xr, cab.hw - 0.012, hr, yh, yr, 8 if L > 1.3 else 6); c.maska = (cab.x1 - 0.004, yh, xr, yr)
    dziob(c, xr, hr, 0.20, yr) if nos else radiator(c, xr, hr + 0.012, 0.175, yr + 0.008)
    b = cab.hw - 0.02; w = wf; r = wr / 0.17
    fender(c, [(w + 0.300, 0.185), (w + 0.292, 0.270), (w + 0.235, 0.365 * r), (w + 0.10, 0.425 * r), (w - 0.05, 0.425 * r), (w - 0.19, 0.350 * r), (w - 0.30, 0.245), (w - 0.40, 0.172), (w - 0.50, 0.153)], [hr + 0.03, hr - 0.01, hr - 0.01, hr + 0.02, hr + 0.06, b, b], [W - 0.07, W - 0.005, W + 0.012, W + 0.014, W + 0.014, W + 0.012, W + 0.010])
    w = wrx; fender(c, [(w + 0.46, 0.153), (w + 0.37, 0.172), (w + 0.28, 0.245), (w + 0.18, 0.345 * r), (w + 0.04, 0.418 * r), (w - 0.11, 0.405 * r), (w - 0.23, 0.330 * r), (w - 0.300, 0.235), (w - 0.325, 0.170)], [b, b, b, b - 0.02, b - 0.05, b - 0.08], [W + 0.010, W + 0.012, W + 0.014, W + 0.014, W + 0.006, W - 0.03])
    if fartuch:  # osłonięte tylne koła
        a = np.linspace(-0.215, 0.215, 15 if c.q else 5); t = np.array([0.128 + (0.418 * r - 0.075 - 0.128) * (1 - (abs(v) / 0.24) ** 2.6) for v in a])
        for sd in (1, -1):
            G = np.array([[(w + x, 0.128 + (y - 0.128) * k, sd * (W + 0.016 + 0.010 * np.sin(k * np.pi) * (1 - (x / 0.24) ** 2))) for x, y in zip(a, t)] for k in np.linspace(0, 1, 7 if c.q else 2)]); c.surf(G, BLO, flip=sd > 0); c.surf(G - [0, 0, sd * 0.004], CIE, flip=sd < 0)
            if c.q: c.tube([(w + x, 0.128 + (y - 0.128) * 0.30, sd * (W + 0.0275)) for x, y in zip(a[2:-2], t[2:-2])], 0.0035, CHR, 6)
    board(c, wrx + 0.44, wf - 0.48, b - 0.01, W + 0.008); under(c, -L * 0.86, xr - 0.03, hr); under(c, wrx + 0.30, wf - 0.34, cab.hw - 0.03, 0.12, 0.24)
    c.surf(np.array([[(x, y, z) for z in np.linspace(-hr, hr, 5)] for x, y in ((xr + 0.02, 0.20), (xr + 0.05, 0.165), (L * 0.96, 0.150))]), BLO, flip=True)  # osłona pod chłodnicą
    lamps(c, xr + 0.035, 0.455, W - 0.135) if not nos else lamps(c, xr + 0.060, 0.430, W - 0.150, 0.060, False, LAK); c.part = ZPR; bumper(c, L + 0.045, W + 0.005, 1); c.part = 0
    if rear: c.part = ZTY; bumper(c, -L - 0.035, W + 0.005, -1); c.part = 0; tails(c, wrx - 0.33, 0.335, W - 0.08)
    if side_spare:
        for sd in (1, -1): tyre(c, (wf - 0.255, 0.37, sd * (W - 0.045)), wr * 0.96, 'z', 0.045, spokes=20)
    c.part = ZPR; c.box(L + 0.045, 0.254, -0.080, L + 0.050, 0.318, 0.080, BIA); c.part = 0
    if rear: c.part = ZTY; c.box(-L - 0.050, 0.254, -0.080, -L - 0.045, 0.318, 0.080, BIA); c.box(-L - 0.045, 0.215, -0.012, -L - 0.036, 0.300, 0.012, CIE); c.part = 0  # tablice rejestracyjne


def doors(c, cab, xs, y0=0.225, handle=0.085):
    """szczeliny drzwi i klamki; xs = lista (tył, przód, strona klamki)"""
    if not c.q: return
    for nr, (a, b, h) in enumerate(xs):
        cab.line(c, [(a, y0), (a, cab.sh + 0.005)]); cab.line(c, [(b, y0), (b, cab.sh + 0.005)]); cab.line(c, [(a, y0), (b, y0)]); x = a + 0.035 if h < 0 else b - 0.035; y = cab.belt - 0.045
        for sd in (1, -1):
            c.part = 0 if nr else DPR if sd > 0 else DLE; z = sd * (cab.z(y) + 0.012); c.tube([(x - 0.028, y, z), (x, y + 0.002, z + sd * 0.002), (x + 0.028, y, z)], 0.0045, CHR, 8); c.tube([(x + 0.02 * h * -1, y, sd * cab.z(y)), (x + 0.02 * h * -1, y, z)], 0.006, CHR, 8)
        c.part = 0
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
    if not c.q:
        for sd in (1, -1): c.surf(G * [1, 1, sd], LAK, flip=sd > 0)
        return
    r0, r1, k0 = 1, n - 4, 6; pt = np.zeros((n - 1, G.shape[1] - 1), int); pt[r0:r1, k0:] = KLA; H = G[r0:r1 + 1, k0:]
    for sd in (1, -1):
        c.surf(G * [1, 1, sd], LAK, flip=sd > 0, parts=pt); I = H - [0, 0.008, 0]
        with c.on(KLA): c.surf(I * [1, 1, sd], TAP, flip=sd < 0)
        lp = np.concatenate([H[0, ::-1], H[1:, 0], H[-1, 1:]]) * [1, 1, sd]; dn = np.array([0, 0.012, 0])
        with c.on(KLA): c.both(np.stack([lp, lp - dn * 0.7]), CIE)
        fl = lp.copy(); fl[:, 1] = 0.235; fl[:, 2] *= 0.97; c.both(np.stack([lp + [0, 0.0012, 0], lp - dn]), CIE)
        with c.on(SCH): c.both(np.stack([lp - dn, fl]), TAP); mi = fl.copy(); mi[:, 2] = 0; c.both(np.stack([fl, mi]), GUM)
    with c.on(KLA): c.tube([(H[-2, -1, 0], H[-2, -1, 1] + 0.012, z) for z in np.linspace(-0.035, 0.035, 4)], 0.005, CHR)
    c.klapa = (float(H[0, -1, 0]), float(H[0, -1, 1]), float(H[-1, -1, 0]), float(H[0, 0, 2]))


def kufer(c, x0, x1, y0, y1, hw):
    """kufer podróżny na bagażniku: skóra pod lakier, okute rogi, wieko na zawiasach od strony kabiny"""
    ys, t = y1 - 0.060, 0.008
    if not c.q: c.box(x0, y0, -hw, x1, y1, hw, LAK); return
    c.box(x0, y0, -hw, x1, y0 + t, hw, LAK); c.box(x0, y0, -hw, x0 + t, ys, hw, LAK); c.box(x1 - t, y0, -hw, x1, ys, hw, LAK); c.box(x0 + t, y0, -hw, x1 - t, ys, -hw + t, LAK); c.box(x0 + t, y0, hw - t, x1 - t, ys, hw, LAK)
    with c.on(SCH):
        e = t + 0.001; c.box(x0 + e, y0 + e, -hw + e, x1 - e, y0 + e + 0.004, hw - e, TAP)
        for a, b in (((x0 + e, -hw + e), (x0 + e, hw - e)), ((x1 - e, -hw + e), (x1 - e, hw - e)), ((x0 + e, -hw + e), (x1 - e, -hw + e)), ((x0 + e, hw - e), (x1 - e, hw - e))): c.both(np.array([[(a[0], y, a[1]), (b[0], y, b[1])] for y in (y0 + e, ys - 0.001)]), TAP)
    with c.on(KLA):
        o, r = 0.004, 0.016; a = np.linspace(0, np.pi / 2, 5); pr = [(x0 - o, ys)] + [(x0 - o + r - r * np.cos(v), y1 - r + r * np.sin(v)) for v in a] + [(x1 + o - r + r * np.sin(v), y1 - r + r * np.cos(v)) for v in a] + [(x1 + o, ys)]
        c.surf(np.array([[(x, y, z) for x, y in pr] for z in (-hw - o, hw + o)]), LAK)
        for sd in (1, -1): m = np.tile([(x0 + x1) / 2, ys, sd * (hw + o)], (len(pr), 1)); c.both(np.stack([m, np.array([(x, y, sd * (hw + o)) for x, y in pr])]), LAK)
        c.quad((x0, ys + 0.001, -hw), (x1, ys + 0.001, -hw), (x1, ys + 0.001, hw), (x0, ys + 0.001, hw), TAP)
        for z in (-hw * 0.6, hw * 0.6): c.box(x0 - 0.009, ys - 0.004, z - 0.014, x1 + 0.006, y1 + 0.003, z + 0.014, WNE); c.box(x0 - 0.013, ys + 0.004, z - 0.010, x0 - 0.008, ys + 0.024, z + 0.010, CHR)
        c.box(x0 - 0.010, ys - 0.010, -0.018, x0 - 0.003, ys + 0.020, 0.018, CHR)
    for z in (-hw * 0.6, hw * 0.6): c.box(x0 - 0.005, y0 - 0.002, z - 0.014, x1 + 0.003, ys - 0.005, z + 0.014, WNE)
    c.klapa = (x1 + 0.004, y1, x0, hw)


def silnik(c, xa, xb, ha, hb, ya, yb, cyl=6):
    """komora silnika: rzędówka z dolnymi zaworami, osprzęt, chłodnica od środka, ściana grodziowa"""
    if not c.q: return
    L = xb - xa; x0, x1 = xa + 0.10, xb - 0.150; hw, m = 0.060, x1 - x0; yh = min(ya, yb) - 0.185; top = lambda x: ya + (yb - ya) * (x - xa) / L
    with c.on(SIL):
        c.box(xa + 0.002, 0.205, -hb + 0.004, xb - 0.045, 0.210, hb - 0.004, ED)
        c.box(x0, 0.215, -hw, x1, yh, hw, EZ); c.box(x0 - 0.008, 0.212, -hw - 0.012, x1 + 0.008, 0.245, hw + 0.012, EZ); c.box(x0 + 0.004, yh, -hw + 0.004, x1 - 0.004, yh + 0.028, hw - 0.004, EI)  # blok i głowica
        c.box(x0 - 0.045, 0.225, -hw * 0.75, x0, yh - 0.04, hw * 0.75, EI)  # dzwon sprzęgła
        for k in range(cyl):
            x = x0 + m * (k + 0.5) / cyl; c.lathe([(0, 0.0085), (0.008, 0.0085), (0.009, 0.005), (0.026, 0.0045), (0.027, 0.0025), (0.034, 0.002)], BIA if False else EA, (x, yh + 0.028, 0.012), 'y', 10)
            dx = x0 + m * 0.38; p = [(x, yh + 0.058, 0.012), (x + (dx - x) * 0.15, yh + 0.085, 0.004), (x + (dx - x) * 0.7, yh + 0.090, -0.036), (dx + 0.004 * (k - 2.5), yh + 0.066, -0.052)]; c.tube(spline(p, 9), 0.0026, EG, 6)  # przewody zapłonowe
            for sd in (1, -1): c.lathe([(0, 0.0055), (0.005, 0.0055), (0.0055, 0.001)], EA, (x + 0.014 * sd, yh + 0.028, -0.030 * sd), 'y', 6)
            c.tube(spline([(x, yh - 0.030, hw), (x, yh - 0.030, hw + 0.020), (x, yh - 0.050, hw + 0.034)], 6), 0.0105, EX, 9)  # króćce wydechu
        c.tube([(x0 + 0.01, yh - 0.054, hw + 0.036), (x1 - 0.01, yh - 0.054, hw + 0.036)], 0.0135, EX, 10); c.tube(spline([(x0 + 0.024, yh - 0.054, hw + 0.036), (x0 + 0.008, yh - 0.066, hw + 0.038), (x0 + 0.006, 0.26, hw + 0.036), (x0 - 0.004, 0.215, hw + 0.030), (x0 - 0.05, 0.200, hw + 0.02)], 12), 0.0125, EX, 9)
        c.tube([(x0 + 0.03, yh - 0.018, hw + 0.040), (x1 - 0.03, yh - 0.018, hw + 0.040)], 0.0110, EA, 10)  # kolektor ssący, gaźnik, filtr
        xc = x0 + m * 0.5; c.lathe([(0, 0.018), (0.030, 0.018), (0.034, 0.012), (0.050, 0.012)], EM, (xc, yh - 0.012, hw + 0.062), 'y', 14); c.lathe([(0.0, 0.010), (0.002, 0.034), (0.008, 0.040), (0.040, 0.040), (0.047, 0.034), (0.049, 0.001)], EB, (xc, yh + 0.036, hw + 0.062), 'y', 24); c.lathe([(0.018, 0.0405), (0.028, 0.0405)], ECH, (xc, yh + 0.036, hw + 0.062), 'y', 24)
        dx = x0 + m * 0.38; c.lathe([(0, 0.010), (0.040, 0.012), (0.045, 0.020), (0.062, 0.020), (0.074, 0.012), (0.076, 0.001)], EG, (dx, yh - 0.012, -0.052), 'y', 14)  # rozdzielacz
        c.lathe([(-0.055, 0.001), (-0.054, 0.024), (-0.045, 0.028), (0.045, 0.028), (0.054, 0.024), (0.055, 0.001)], EB, (x1 - 0.075, yh - 0.075, -hw - 0.030), 'x', 18)  # prądnica
        c.lathe([(0.055, 0.020), (0.057, 0.024), (0.064, 0.018), (0.070, 0.024), (0.072, 0.020), (0.073, 0.001)], EI, (x1 - 0.075, yh - 0.075, -hw - 0.030), 'x', 18)
        c.lathe([(0, 0.009), (0.060, 0.009), (0.061, 0.016), (0.074, 0.016), (0.075, 0.001)], EB, (x0 + m * 0.72, yh - 0.020, -hw - 0.014), 'y', 14); c.tube([(x0 + m * 0.18, yh - 0.09, -hw - 0.006), (x0 + m * 0.18, yh + 0.004, -hw - 0.012)], 0.0022, EA, 5)  # wlew oleju, bagnet
        c.lathe([(0, 0.022), (0.050, 0.022), (0.056, 0.016), (0.057, 0.001)], EM, (x0 + m * 0.10, yh - 0.075, -hw - 0.028), 'y', 14)  # osadnik paliwa
        yf = yh - 0.045; c.lathe([(0, 0.030), (0.020, 0.030), (0.021, 0.014), (0.048, 0.012), (0.049, 0.001)], EI, (x1, yf, 0), 'x', 18)  # pompa i wiatrak
        for k in range(4):
            a = k * np.pi / 2 + 0.4; d, n = np.array([0, np.cos(a), np.sin(a)]), np.array([0, -np.sin(a), np.cos(a)]); o = np.array([x1 + 0.044, yf, 0]); c.both(np.array([[o + d * r + n * w * v + np.array([0.012 * v, 0, 0]) for v in (-1, 0, 1)] for r, w in ((0.012, 0.010), (0.055, 0.022), (0.090, 0.024), (0.098, 0.016))]), EB)
        for y, r in ((yf, 0.030), (0.245, 0.034)): c.lathe([(0.024, r * 0.4), (0.0245, r), (0.028, r * 0.86), (0.0315, r), (0.032, r * 0.4)], EI, (x1, y, 0), 'x', 20)
        t = np.linspace(0, 2 * np.pi, 30); lp = np.array([(x1 + 0.028, (yf if np.cos(v) > 0 else 0.245) + (0.030 if np.cos(v) > 0 else 0.034) * np.cos(v), (0.030 if np.cos(v) > 0 else 0.034) * np.sin(v)) for v in t]); c.tube(lp, 0.0040, EG, 6)  # pasek
        c.tube(spline([(x1 - 0.02, yh + 0.030, 0.0), (x1 + 0.03, yh + 0.062, 0.004), (xb - 0.085, yh + 0.075, 0.008), (xb - 0.045, yh + 0.080, 0.008)], 12), 0.0165, EG, 12)  # wąż chłodnicy
        for q_ in (x1 + 0.012, xb - 0.062): c.tube([(q_, yh + 0.050 + (0.026 if q_ > x1 + 0.02 else 0), 0.004), (q_ + 0.008, yh + 0.054 + (0.026 if q_ > x1 + 0.02 else 0), 0.005)], 0.0185, ECH, 12)
        c.box(xb - 0.050, 0.215, -hb + 0.010, xb - 0.040, min(ya, yb) - 0.050, hb - 0.010, EB); [c.box(xb - 0.052, 0.225, z - 0.0015, xb - 0.0495, min(ya, yb) - 0.060, z + 0.0015, EM) for z in np.linspace(-hb + 0.02, hb - 0.02, 15)]
        c.box(xa + 0.003, 0.36, -ha * 0.72, xa + 0.045, 0.445, -ha * 0.30, EG); [c.lathe([(0, 0.006), (0.010, 0.0055), (0.011, 0.001)], EM, (xa + 0.024, 0.445, -ha * f), 'y', 8) for f in (0.38, 0.64)]; c.tube(spline([(xa + 0.024, 0.457, -ha * 0.64), (xa + 0.05, 0.47, -ha * 0.6), (x0 - 0.01, yh, -0.05), (x0 + 0.02, yh - 0.04, -hw - 0.004)], 9), 0.0036, ER, 6)  # akumulator
        c.lathe([(0, 0.016), (0.060, 0.016), (0.062, 0.008), (0.066, 0.001)], EB, (xa + 0.022, ya - 0.150, ha * 0.18), 'y', 12); c.tube(spline([(xa + 0.022, ya - 0.082, ha * 0.18), (xa + 0.07, ya - 0.070, ha * 0.05), (dx, yh + 0.085, -0.04), (dx, yh + 0.068, -0.052)], 9), 0.0028, EG, 6)  # cewka
        c.box(xa + 0.003, ya - 0.150, -ha * 0.55, xa + 0.018, ya - 0.090, -ha * 0.15, EA)
        for sd in (1, -1): c.tube([(xa + 0.004, top(xa) - 0.035, sd * ha * 0.62), (xb - 0.045, top(xb) - 0.050, sd * hb * 0.55)], 0.0045, EB, 6)  # rozpórki
        c.tube([(xa + 0.002, 0.40, -0.15), (xa + 0.10, 0.33, -hb + 0.03), (xb - 0.20, 0.215, -hb + 0.02)], 0.0080, EB, 8)


def pad(c, prof, zc, h, slot, n=15, r=0.022, tuft=0.004, pl=0, pik=0):
    """poducha: zamknięty wypukły profil (x, y) wzdłuż z, zaokrąglone końce, przeszycia co pl, pik = w karo"""
    p = np.array(prof, float); k = (6 if pik else 3) if c.q else 2; p = np.concatenate([spline(np.array([p[i - 1], p[i], p[(i + 1) % len(p)], p[(i + 2) % len(p)]]), 3 * k + 1)[k:2 * k] for i in range(len(p))]) if c.q else p; p = np.r_[p, p[:1]]; m = p[:-1].mean(0)
    e = np.linspace(0, 1, 4 if c.q else 2); z = np.r_[-h + r * (1 - np.cos(e * np.pi / 2)), np.linspace(-h + r, h - r, n if c.q else 2)[1:-1], h - r * (1 - np.cos(e[::-1] * np.pi / 2))]; q = np.r_[np.sin(e * np.pi / 2), np.ones((n if c.q else 2) - 2), np.sin(e[::-1] * np.pi / 2)]
    s = 1 - 0.13 * (1 - q); w = np.abs(np.sin((z / pl) * np.pi)) ** 0.5 if pl and c.q else np.ones(len(z)); d = p - m; l = np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6)
    W = np.tile(w[:, None], (1, len(p)))
    if pik and c.q: u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))] / pl; v = z[:, None] / pl; W = (np.abs(np.sin((u + v) * np.pi / 1.0)) * np.abs(np.sin((u - v) * np.pi / 1.0))) ** 0.35
    G = np.array([np.c_[m + d * s[i] - d / l * tuft * (1 - W[i][:, None]), np.full(len(p), zc + z[i])] for i in range(len(z))]); du, dv = np.gradient(G, axis=0), np.gradient(G, axis=1); f = (np.cross(du, dv)[..., :2] * (G[..., :2] - m)).sum() < 0; c.surf(G, slot, flip=f, wrap=True)
    for i, sg in ((0, -1), (-1, 1)): N = np.tile([0, 0, float(sg)], (2, len(p), 1)); E = np.stack([np.tile([m[0], m[1], G[i, 0, 2]], (len(p), 1)), G[i]]); g = np.cross(E[1, 0] - E[0, 0], E[1, 1] - E[0, 0])[2]; F = [[0, len(p) + j, len(p) + j + 1] if g * sg > 0 else [0, len(p) + j + 1, len(p) + j] for j in range(len(p) - 1)]; c.add(E, N, F, slot)


def bench(c, b, h, yb, yf=0.246, ys=0.325, slot=WNE, zc=0.0, typ='plisy', zd=0.15, dl=0.0):
    """kanapa: siedzisko i oparcie (b = położenie oparcia, yb = jego góra); w każdym typie ta sama linia siedzenia, więc ludzie siedzą tak samo"""
    S = [(b - 0.01, yf + 0.015), (b + 0.195 - dl, yf + 0.015), (b + 0.215 - dl, yf + 0.045), (b + 0.200 - dl, ys), (b + 0.10 - dl * 0.5, ys + 0.004), (b, ys - 0.008)]
    O = [(b + 0.020, ys - 0.015), (b + 0.012, ys + 0.07), (b - 0.014, yb - 0.02), (b - 0.040, yb), (b - 0.066, yb - 0.025), (b - 0.058, ys), (b - 0.050, yf), (b - 0.01, yf)]
    if typ == 'plisy': pad(c, S, zc, h, slot, pl=0.0833); pad(c, O, zc, h, slot, pl=0.0833)
    elif typ == 'pik': pad(c, S, zc, h, slot, n=33, pl=0.052, pik=1); pad(c, O, zc, h, slot, n=33, pl=0.052, pik=1)
    elif typ == 'gladka':  # gładkie obicie z wypustką na krawędzi
        pad(c, S, zc, h, slot); pad(c, O, zc, h, slot)
        if c.q: [c.tube([(x, y, z) for z in np.linspace(zc - h + 0.018, zc + h - 0.018, 9)], 0.0026, slot, 6) for x, y in ((b + 0.2085, ys - 0.012), (b - 0.022, yb - 0.006))]
    elif typ == 'lawka':  # robocza ławka z dwóch poduch na skrzyni
        for sd in (-1, 1): pad(c, S, zc + sd * h / 2, h / 2 - 0.004, slot, n=9, r=0.030); pad(c, O, zc + sd * h / 2, h / 2 - 0.004, slot, n=9, r=0.030)
        c.box(b - 0.045, yf - 0.006, zc - h, b + 0.185, yf + 0.030, zc + h, BLO)
    else:  # kubły: dwa wąskie fotele z wałkami po bokach
        for sd in (-1, 1):
            z = zc + sd * zd; k = min(0.112, h - zd); pad(c, S, z, k, slot, n=13, r=0.034, pl=0.0448, tuft=0.0028); pad(c, O, z, k, slot, n=13, r=0.052, pl=0.0448, tuft=0.0028)
            if c.q:
                for e in (-1, 1): c.tube([(b + 0.205, ys - 0.018, z + e * (k - 0.006)), (b + 0.12, ys + 0.004, z + e * (k - 0.004)), (b + 0.045, ys + 0.012, z + e * (k - 0.004)), (b + 0.016, ys + 0.060, z + e * (k - 0.006)), (b - 0.006, ys + 0.130, z + e * (k - 0.012)), (b - 0.026, yb - 0.030, z + e * (k - 0.030))], [0.006, 0.011, 0.013, 0.013, 0.011, 0.006], slot, 10)


def wytnij(c, xr, zr, yr, od=0, brzegi=False):
    """prostokątny otwór (zr × yr) w pionowych ścianach leżących w przedziale xr; trójkąty na brzegu są przycinane, od = dopiero od tej siatki, brzegi = razem z krawędziami listew"""
    pl = ((2, zr[0], -1), (2, zr[1], 1), (1, yr[0], -1), (1, yr[1], 1)); baza = np.cumsum([0] + [len(p) for p in c.P]); nowe = []
    for k in range(od, len(c.P)):
        Q, M, F = c.P[k], c.N[k], c.F[k] - baza[k]
        if not len(F) or c.S[k][0] // 16 or c.S[k][0] % 16 == SZY: continue
        A = Q[F]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-12); lo, hi = A.min(1), A.max(1)
        w = (brzegi | (np.abs(g[:, 0]) > 0.7)) & (lo[:, 0] > xr[0]) & (hi[:, 0] < xr[1]) & (hi[:, 2] > zr[0] + 1e-6) & (lo[:, 2] < zr[1] - 1e-6) & (hi[:, 1] > yr[0] + 1e-6) & (lo[:, 1] < yr[1] - 1e-6)
        if not w.any(): continue
        for t in F[w]:
            r = np.c_[Q[t], M[t]]  # to, co zostało wewnątrz kolejnych brzegów; na zewnątrz każdego brzegu powstaje osobny kawałek
            for ax, v, sg in pl:
                d = (r[:, ax] - v) * sg; o, n = [], []
                for i in range(len(r)):
                    j = (i + 1) % len(r); (o if d[i] > 0 else n).append(r[i])
                    if (d[i] > 0) != (d[j] > 0): m = r[i] + (r[j] - r[i]) * (d[i] / (d[i] - d[j])); o.append(m); n.append(m)
                if len(o) > 2: nowe.append((np.array(o), c.S[k][0]))
                r = np.array(n)
                if len(r) < 3: break
        c.F[k] = c.F[k][~w]
    for r, sl in nowe: c.add(r[:, :3], r[:, 3:], [[0, i, i + 1] for i in range(1, len(r) - 1)], sl % 16)


WNEKA = 0.092  # o tyle wnęka na stopy wchodzi pod maskę


def wneka(c, cab):
    """wnęka na stopy: gródź pod deską cofnięta pod maskę po obu stronach silnika, z pochyłą podłogą, o którą opierają się buty"""
    x, hw, y0, y1 = cab.x1, cab.hw - 0.03, 0.2461, 0.372; zi, zo, d = 0.0565, min(hw - 0.006, cab.hw - 0.056), WNEKA; mat = WN.W[c.nm].get('sciany', TAP); mat = CIE if mat == LAK else mat
    for Q, F, S_, b0 in zip(c.P, c.F, c.S, np.cumsum([0] + [len(q) for q in c.P])):  # błotnik zachodzi od spodu na bok maski: wnęka kończy się przed nim
        if not len(F) or S_[0] != BLO: continue
        A = Q[F - b0]; w = np.array([(u, v, 1 - u - v) for u in np.linspace(0, 1, 6) for v in np.linspace(0, 1, 6) if u + v <= 1.001]); T = np.einsum('kj,njl->nkl', w, A).reshape(-1, 3); t = np.abs(T[(T[:, 0] > x + 0.015) & (T[:, 0] < x + d + 0.006) & (T[:, 1] > y0) & (T[:, 1] < y1) & (np.abs(T[:, 2]) > 0.16)][:, 2])
        if len(t): zo = min(zo, t.min() - 0.006)
    c.wneka_ = zo
    p = [(x - 0.016, y1), (x + 0.055, y1 - 0.004), (x + d, y1 - 0.016), (x + d, y0 + 0.070), (x + d - 0.050, y0 + 0.035), (x + d - 0.100, y0), (x - 0.016, y0)]
    for sd in (1, -1):
        a, b = sorted((sd * zi, sd * zo)); wytnij(c, (x - 0.052, x + 0.012), (a, b), (y0, y1)); m = np.array([x + 0.035, 0.31, (a + b) / 2])
        for q0, q1, sl in [(p[i], p[i + 1], mat if i < 2 else GUM) for i in range(6)]:
            for e, s_ in ((0.0, sl), (0.003, EG)):  # od środka i spod maski
                v = [np.array(t, float) for t in ((*q0, a), (*q1, a), (*q1, b), (*q0, b))]; n = np.cross(v[1] - v[0], v[2] - v[0]); n /= np.linalg.norm(n); o = np.sign((m - v[0]) @ n) or 1.0
                v = [t - n * o * e for t in v]; c.quad(*(v if (o > 0) == (e == 0) else v[::-1]), s_)
        for z, o in ((a, 1.0), (b, -1.0)):
            for e, s_ in ((0.0, mat), (0.003, EG)):
                P_ = np.array([(u, v, z - o * e) for u, v in p]); w = o if e == 0 else -o; f = [[0, i, i + 1] for i in range(1, len(P_) - 1)]; g = np.cross(P_[1] - P_[0], P_[2] - P_[0])[2]; c.add(P_, np.tile([0, 0, w], (len(P_), 1)), f if g * w > 0 else [t[::-1] for t in f], s_)


TYL_DL = {'TUDOR': 0.060, 'OPLYW': 0.034}  # o tyle krótsza tylna kanapa, żeby buty miały gdzie stanąć


def inside(c, cab, benches, xw, slot=WNE, zd=-0.15, crank=(), up=0.0):
    """kabina: podłoga, kanapy, deska z zegarami, kolumna kierownicy, pedały, dźwignie, lusterko; kierowca po lewej (z < 0)"""
    hw, x1, bl = cab.hw - 0.03, cab.x1 - 0.013, cab.belt; c.cab, c.kab = cab, (benches[0], up, xw, zd); c.kier = xk, yk = kolo_kier(c, cab, benches[0], up, xw); c.box(cab.x0 + 0.03, 0.236, -hw, x1 + 0.004, 0.246, hw, GUM)
    s = WN.W[c.nm]
    for i, b in enumerate(benches): bench(c, b, hw - 0.012, min(bl + 0.055, 0.61 + up), 0.246 + up, (getattr(c, 'bio_', None) or 0.362 + up) - 0.037, slot=s.get('tyl', slot) if i else slot, typ=('plisy' if s['siedz'] == 'kubly' else s['siedz']) if i else s['siedz'], zd=abs(zd), dl=TYL_DL.get(c.nm, 0) if i else 0)
    zs = np.linspace(-hw + 0.004, hw - 0.004, 5); P = [(x1, bl + 0.006), (x1 - 0.035, bl + 0.004), (x1 - 0.060, bl - 0.012), (x1 - 0.066, bl - 0.040), (x1 - 0.060, bl - 0.105), (x1 - 0.045, bl - 0.118), (x1, bl - 0.118)]; P = spline(P, 19) if c.q else P
    c.surf(np.array([[(x, y, z) for z in zs] for x, y in P]), s['deska'], flip=False); c.tube([(xk + 0.004, yk, zd), (x1 - 0.002, s_wheel(cab) - 0.082, zd)], 0.008, CIE, 8)
    if not c.q: return
    b_ = c.bio_ if getattr(c, 'bio_', None) else 0.362 + up; e = np.array([benches[0] + 0.115, b_ + 0.300]); w = np.array([xk, yk]) + np.array([np.sin(0.68), np.cos(0.68)]) * 0.046; xd = x1 - 0.046; d = (w - e) / (w - e)[0]
    c.desk = (xd, float(np.clip(e[1] + d[1] * (xd - e[0]), bl + 0.031, bl + 0.052)))  # środek puszki zegarów (kokpit.py): tam, gdzie kierowca patrzy nad piastą, pod wieńcem
    if 'przegroda' in s['dod']:  # limuzyna z szoferem: szyba w drewnianej ramie za przednią kanapą
        xp = benches[0] - 0.074; y0, y1 = min(bl + 0.055, 0.61 + up) - 0.035, cab.sh + 0.010; w = hw - 0.010; c.box(xp - 0.012, 0.250, -w, xp + 0.006, y0, w, TAP)
        for a, b, r in (((y0, -w), (y0, w), 0.0085), ((y1, -w), (y1, w), 0.0070), ((y0, -w), (y1, -w), 0.0070), ((y0, w), (y1, w), 0.0070), ((y0, 0), (y1, 0), 0.0040)): c.tube([(xp, a[0], a[1]), (xp, b[0], b[1])], r, DRE if r > 0.005 else CHR, 8)
        c.quad((xp, y0, -w), (xp, y0, w), (xp, y1, w), (xp, y1, -w), SZY)
    if 'porecz' in s['dod'] or 'przegroda' in s['dod'] or c.nm == 'PHAETON' and len(benches) > 1: xp = benches[0] - (0.074 if 'porecz' in s['dod'] else 0.090); c.tube([(xp, bl - 0.030, z) for z in np.linspace(-hw + 0.05, hw - 0.05, 7)], 0.0050, CHR, 8) if c.nm != 'PHAETON' else None
    if 'firanki' in s['dod']:  # upięte firanki przy tylnych szybach
        for l, r in cab.wins[1:]:
            for sd in (1, -1):
                for m, e in ((l + 0.004, 1), (r - 0.004, -1)): u = np.linspace(0, 1, 13); yy = np.linspace(cab.sh - 0.004, bl + 0.006, 7); c.both(np.array([[(m + e * u_ * 0.050 * (1 - 0.55 * np.sin(np.pi * min(1, (cab.sh - y) / 0.20)) ** 2), y, sd * (cab.z(y) - 0.0200 + 0.0040 * np.sin(u_ * 26))) for u_ in u] for y in yy]), TAP)
    for x in crank:  # korbki szyb, podłokietniki
        for sd in (1, -1):
            c.part = (DPR if sd > 0 else DLE) if cab.door and cab.door[0] < x < cab.door[1] else 0; z = sd * (cab.z(bl - 0.06) - 0.014); c.lathe([(0, 0.009), (sd * -0.005, 0.009), (sd * -0.007, 0.004)], CHR, (x, bl - 0.055, z), 'z', 12, out=-sd); c.tube([(x, bl - 0.055, z - sd * 0.006), (x - 0.030, bl - 0.070, z - sd * 0.010)], 0.0028, CHR, 6); c.tube([(x - 0.030, bl - 0.070, z - sd * 0.008), (x - 0.030, bl - 0.070, z - sd * 0.024)], 0.004, BLO, 8)
            c.box(x - 0.17, bl - 0.115, min(z, z - sd * 0.030), x - 0.02, bl - 0.098, max(z, z - sd * 0.030), slot)
    c.part = 0


def s_wheel(cab): return cab.belt - 0.005 + (0.0 if cab.wind else 0.020)  # w kabriolecie wyżej, żeby wieniec nie przecinał zegarów


def kolo_kier(c, cab, b, up, xw):
    """środek kierownicy (x, y): zawsze przed puszką zegarów (lico przy x1 - 0.046), z miejscem na palce, i na takiej wysokości, żeby kierowca widział małe zegary pod górą wieńca, a nie przez nią"""
    k = c.skala; xd = cab.x1 - 0.013 - 0.046; x = min(xw, xd - 0.080); y0 = s_wheel(cab); ex, ey = b + 0.115 / k, (getattr(c, 'bio_', None) or 0.362 + up) + 0.300 / k  # kierownica i kierowca nie rosną z ciężarówką
    xt, yt = xd + 0.010, cab.belt + 0.031 + 0.034; y = ey + (yt - ey) * (x + 0.0418 / k - ex) / (xt - ex) - 0.0517 / k; return x, y0 + float(np.clip((y - y0) * 0.75, 0.0, 0.034))


def steering(c, typ):
    """sama kierownica: oś +x (w grze pochylana i obracana), promień wieńca zawsze 0.088, bo do niego dopasowane są dłonie; wieniec ma materiał 0 (barwę daje model auta).
    BANJO: trzy ramiona ze sprężystych drutów, LUKS: gęste druty i pierścień klaksonu, PROSTA: płaskie stalowe ramiona, CIEZ i STARA: cztery ramiona na krzyż, SPORT: wiercone aluminium i nity,
    SZNUR: wyścigowa owinięta sznurkiem, DECO: dwa skrzydła. Ramiona wchodzą w wieniec nad dłońmi albo pod nimi, więc palce obejmują sam wieniec, a zegary widać między ramionami"""
    Y, X, R, r0, q = (0.36, np.pi - 0.36, 1.5 * np.pi), tuple(np.pi * (0.25 + 0.5 * k) for k in range(4)), 0.088, 0.0062, c.q; SZ = X if typ in ('CIEZ', 'STARA', 'SZNUR') else Y[:2] if typ == 'DECO' else Y; f = np.linspace(0, 2 * np.pi, 11 if q else 5); kier = lambda t: (np.array([0, np.sin(t), np.cos(t)]), np.array([0, np.cos(t), -np.sin(t)]))
    if typ == 'SZNUR' and q:  # skośne zwoje sznurka
        T, A = np.linspace(0, 2 * np.pi, 226), np.linspace(0, 2 * np.pi, 9); G = np.array([[(-(0.0056 + 0.0008 * abs(np.sin(t * 45 + a * 0.5))) * np.cos(a), (R + (0.0056 + 0.0008 * abs(np.sin(t * 45 + a * 0.5))) * np.sin(a)) * np.sin(t), (R + (0.0056 + 0.0008 * abs(np.sin(t * 45 + a * 0.5))) * np.sin(a)) * np.cos(t)) for a in A] for t in T])
        g = np.cross(G[1, 0] - G[0, 0], G[0, 1] - G[0, 0]); c.surf(G, LAK, wrap=True, flip=(g * (G[0, 0] - np.array([0, 0, R]))).sum() < 0)
    else: c.lathe([(r0 * np.cos(t), R + r0 * np.sin(t)) for t in f], LAK, seg=64 if q else 30)
    def plaskie(t, w0, w1, g, slot, x0=0.004, a=0.014, luk=0.0):  # płaskie ramię: szerokość w0 przy piaście, w1 przy wieńcu
        u, v = kier(t); k = np.linspace(0, 1, 7 if q else 2); L = np.array([[u * (a + (R - 0.002 - a) * k_) + v * e * (w0 + (w1 - w0) * k_) + v * luk * np.sin(np.pi * k_) + [x0 * (1 - k_) + d, 0, 0] for e, d in ((-1, 0), (-0.75, -g), (0.75, -g), (1, 0), (0.75, g), (-0.75, g), (-1, 0))] for k_ in k]); n_ = np.cross(L[1, 1] - L[0, 1], L[0, 2] - L[0, 1]); c.surf(L, slot, flip=n_[0] > 0); return u, v
    for t in SZ:
        u, v = kier(t)
        if not q: c.tube([u * 0.016 + [0.004, 0, 0], u * (R - 0.001)], 0.004, LAK if typ in ('STARA', 'DECO') else BLO if typ in ('PROSTA', 'CIEZ') else CHR, 6); continue
        if typ in ('BANJO', 'LUKS'):
            dr = (-1.5, -0.5, 0.5, 1.5) if typ == 'BANJO' else (-2, -1, 0, 1, 2)
            for k in dr: c.tube([u * 0.016 + v * k * (0.0052 if typ == 'BANJO' else 0.0030) + [0.004, 0, 0], u * 0.055 + v * k * (0.0060 if typ == 'BANJO' else 0.0042) + [0.001, 0, 0], u * (R - 0.001) + v * k * (0.0068 if typ == 'BANJO' else 0.0056)], 0.0013 if typ == 'BANJO' else 0.0011, CHR, 6)
            e = 0.0125 if typ == 'BANJO' else 0.0135; c.tube([u * (R - 0.0100) + v * k for k in (-e, -0.006, 0.006, e)], [0.0022, 0.0032, 0.0032, 0.0022], CHR if typ == 'BANJO' else LAK, 8)
        elif typ == 'PROSTA': plaskie(t, 0.0092, 0.0058, 0.0016, BLO); c.tube([u * 0.022 + [0.0005, 0, 0], u * (R - 0.012) + [-0.0014, 0, 0]], 0.0011, CHR, 5)
        elif typ == 'CIEZ': c.tube([u * 0.018 + [0.008, 0, 0], u * 0.050 + [0.003, 0, 0], u * (R - 0.001)], [0.0052, 0.0044, 0.0040], BLO, 10); c.lathe([(-0.006, 0.0062), (0.006, 0.0062)], BLO, tuple(u * (R - 0.0085)), 'x', 10) if 0 else None
        elif typ == 'STARA': c.tube([u * 0.016 + [0.010, 0, 0], u * 0.045 + [0.005, 0, 0], u * (R - 0.001)], [0.0062, 0.0046, 0.0050], LAK, 10)
        elif typ in ('SPORT', 'SZNUR'):
            plaskie(t, 0.0100, 0.0085 if typ == 'SPORT' else 0.0060, 0.0011, CHR)
            for k, rr in ((0.036, 0.0052), (0.0525, 0.0044), (0.0665, 0.0036)): p = u * k + [0.004 * (1 - (k - 0.014) / 0.072) - 0.0013, 0, 0]; c.lathe([(0.0, rr), (-0.0001, 0.0003)], CIE, tuple(p), 'x', 12, out=-1)
        else:  # DECO
            plaskie(t, 0.0150, 0.0085, 0.0026, LAK, luk=-0.010 if np.cos(t) > 0 else 0.010); c.tube([u * k + v * (-0.010 if np.cos(t) > 0 else 0.010) * np.sin(np.pi * (k - 0.014) / 0.072) + [0.004 * (1 - (k - 0.014) / 0.072) - 0.0034, 0, 0] for k in (0.022, 0.040, 0.058, 0.074)], [0.0024, 0.0020, 0.0014, 0.0006], CHR, 6)
    if q and typ != 'SZNUR':  # żłobki pod palce albo nity
        for t in np.linspace(0, 2 * np.pi, 37 if typ != 'SPORT' else 25)[:-1]:
            if min(abs((t - s_ + np.pi) % (2 * np.pi) - np.pi) for s_ in SZ) < 0.2: continue
            if typ == 'SPORT': u, _ = kier(t); c.lathe([(0.0, 0.0011), (-0.0007, 0.0008), (-0.0009, 0.0002)], CHR, tuple(u * R + [-0.0061, 0, 0]), 'x', 7, out=-1)
            elif typ != 'STARA': a = np.linspace(-0.9, 0.9, 5); c.tube([((-0.0066) * np.cos(b), (R + 0.0066 * np.sin(b)) * np.sin(t), (R + 0.0066 * np.sin(b)) * np.cos(t)) for b in a], 0.0007, CIE, 4)
    if typ == 'LUKS' and q: c.lathe([(0.0016 * np.cos(t) - 0.006, 0.047 + 0.0016 * np.sin(t)) for t in np.linspace(0, 2 * np.pi, 8)], CHR, seg=48); [c.tube([kier(t)[0] * 0.018 + [-0.006, 0, 0], kier(t)[0] * 0.047 + [-0.006, 0, 0]], 0.0013, CHR, 6) for t in (0.5 * np.pi, 1.17 * np.pi, 1.83 * np.pi)]
    pia = {'CIEZ': (0.0260, BLO, BLO), 'STARA': (0.0200, CHR, LAK), 'PROSTA': (0.0215, BLO, BLO), 'SPORT': (0.0190, CHR, BLO), 'SZNUR': (0.0170, CHR, CHR), 'DECO': (0.0240, CHR, LAK), 'LUKS': (0.0215, CHR, LAK), 'BANJO': (0.0215, CHR, BLO)}[typ]; k = pia[0] / 0.0215
    c.lathe([(0.018, 0.012 * k), (0.006, pia[0]), (-0.004, pia[0]), (-0.009, 0.0185 * k), (-0.0105, 0.0160 * k)], pia[1], (0, 0, 0), 'x', 28); c.lathe([(-0.0095, 0.0162 * k), (-0.0120, 0.0135 * k), (-0.0138, 0.0080 * k), (-0.0142, 0.0003)], pia[2], (0, 0, 0), 'x', 24, out=-1)  # klakson
    if q and typ in ('SPORT', 'SZNUR'): [c.lathe([(0, 0.0017), (-0.0012, 0.0015), (-0.0014, 0.0003)], CIE, (-0.0072, 0.0165 * k * np.sin(a), 0.0165 * k * np.cos(a)), 'x', 6, out=-1) for a in np.linspace(0, 2 * np.pi, 7)[:-1]]
    elif q: c.lathe([(-0.0118, 0.0142 * k), (-0.0128, 0.0136 * k), (-0.0126, 0.0128 * k)], CHR, (0, 0, 0), 'x', 24, out=-1)


def sedan(c, kind='sedan'):
    L, W = 1.05, 0.42; cab = Cab(-0.84, 0.30, 0.345, 0.19, 0.535, 0.735, 0.835, [(-0.02, 0.233), (-0.36, -0.075), (-0.63, -0.42)], door=(-0.045, 0.245, 0.225)).build(c, LAK, DAC if kind != 'police' else None); base(c, L, W, 0.17, 0.62, -0.62, cab, 0.30, 0.90, 0.175)
    cab.band(c, 0.520, 0.533, BLO); cab.band(c, 0.745, 0.752, LAK, 0.006); doors(c, cab, [(-0.045, 0.245, -1), (-0.39, -0.055, -1)]); tank(c, -0.97, -0.70, 0.30, 0.16, 0.24); kufer(c, -1.030, -0.846, 0.255, 0.512, 0.285); tyre(c, (0.62 - 0.245, 0.345, 0.385), 0.158, 'z', 0.042, spokes=20)
    inside(c, cab, [-0.12, -0.70], 0.20, crank=(0.13, -0.20))
    if c.q: c.tube([(0.315, 0.80, 0.05), (0.32, 0.60, 0.16)], 0.0018, CIE, 5); c.box(0.30, 0.745, -0.30, 0.345, 0.760, 0.30, DAC)
    if kind == 'taxi':
        n = 26
        for r in range(2):
            for k, xa, xb in [(k, a, b) for k in range(n) for g in (sorted({-0.72 + 0.985 * k / n, -0.72 + 0.985 * (k + 1) / n} | {v for v in (-0.045, 0.245) if -0.72 + 0.985 * k / n < v < -0.72 + 0.985 * (k + 1) / n}),) for a, b in zip(g[:-1], g[1:])]:
                y0, y1 = 0.448 + r * 0.030, 0.478 + r * 0.030
                for sd in (1, -1):
                    c.part = (DPR if sd > 0 else DLE) if c.q and -0.045 < (xa + xb) / 2 < 0.245 else 0; z0, z1 = sd * (cab.z(y0) + 0.002), sd * (cab.z(y1) + 0.002); q = [(xa, y0, z0), (xb, y0, z0), (xb, y1, z1), (xa, y1, z1)]; c.quad(*(q if sd > 0 else q[::-1]), CIE if (k + r) & 1 else BIA)
        c.part = 0
        c.surf(np.array([[(-0.16 + 0.085 * a, 0.826 + 0.075 * h, 0.17 * z) for a, h in ((-1, 0), (-0.96, 0.85), (-0.7, 1), (0.7, 1), (0.96, 0.85), (1, 0))] for z in (-1, -0.97, 0.97, 1)]), KLO, flip=False)
        for z in (-0.17, 0.17): p = [(-0.245, 0.826, z), (-0.075, 0.826, z), (-0.0784, 0.8898, z), (-0.1005, 0.901, z)]; q = [(-0.245, 0.826, z), (-0.1005, 0.901, z), (-0.2195, 0.901, z), (-0.2416, 0.8898, z)]; c.quad(*(p if z > 0 else p[::-1]), KLO); c.quad(*(q if z > 0 else q[::-1]), KLO)
    if kind == 'police':
        for xa, xb in ((-0.040, 0.240), (-0.385, -0.060)):  # białe drzwi
            ys = np.linspace(0.23, 0.515, 6)
            for sd in (1, -1): c.part = (DPR if sd > 0 else DLE) if xa > -0.1 else 0; c.surf(np.array([[(x, y, sd * (cab.z(y) + 0.0022)) for x in (xa, xb)] for y in ys]), BIA, flip=sd > 0); c.part = 0
        a = np.arange(11) * np.pi / 5 + np.pi / 2; r = np.where(np.arange(11) % 2, 0.022, 0.052)
        for sd in (1, -1): c.part = DPR if sd > 0 else DLE; e = np.stack([0.10 + np.cos(a) * r, 0.385 + np.sin(a) * r, np.full(11, sd * (cab.z(0.385) + 0.006))], -1); m = np.tile([0.10, 0.385, sd * (cab.z(0.385) + 0.012)], (11, 1)); c.surf(np.stack([m, e]), CHR, flip=sd < 0); c.part = 0
        c.lathe([(0.0, 0.045), (0.012, 0.045), (0.014, 0.036)], CHR, (-0.10, 0.830, 0), 'y', 18); c.lathe([(0.012, 0.036), (0.05, 0.034), (0.072, 0.024), (0.082, 0.001)], CZE, (-0.10, 0.830, 0), 'y', 18)
        c.lathe([(-0.09, 0.001), (-0.085, 0.022), (-0.02, 0.030), (0.03, 0.036), (0.034, 0.030), (0.02, 0.012), (0.022, 0.001)], CHR, (0.70, 0.475, 0.335), 'x', 16)


def coupe(c):
    cab = Cab(-0.36, 0.27, 0.335, 0.19, 0.525, 0.715, 0.800, [(-0.075, 0.203)], rr=0.12, cap=0.15, door=(-0.11, 0.215, 0.225)).build(c, LAK, DAC); base(c, 0.98, 0.41, 0.17, 0.58, -0.58, cab, 0.27, 0.85, 0.170, 0.565, 0.548); deck(c, cab, -0.93, 0.535); inside(c, cab, [-0.19], 0.13, crank=(0.10,))
    cab.band(c, 0.510, 0.523, BLO); doors(c, cab, [(-0.11, 0.215, -1)]); c.box(0.27, 0.722, -0.29, 0.31, 0.736, 0.29, DAC) if c.q else None
    if c.q: [c.tube([(-0.20, 0.555, sd * 0.336), (-0.30, 0.665, sd * 0.330)], 0.006, CHR, 6) for sd in (1, -1)]; tyre(c, (0.58 - 0.245, 0.345, 0.375), 0.158, 'z', 0.042, spokes=20)


def otwarte(c, cab, sx, dips, dy=0.0):
    """wanna otwartego nadwozia: gruba krawędź z wycięciem na łokieć; sx = pionowe podziały boku (drzwi to pola 1..3)"""
    q = c.q; nc = 5 if q else 2; U = [('f', 0), ('f', 1)] + [('cf', k / nc) for k in range(1, nc)] + [('s', v) for v in sx] + [('cr', k / nc) for k in range(1, nc)] + [('r', 1), ('r', 0)]
    ys = [0.19, 0.225, 0.36, 0.44 + dy, 0.50 + dy, 0.512 + dy, 0.505 + dy, 0.40, 0.28]; ds = [0.030, 0.010, 0.0, 0.0, 0.004, 0.016, 0.030, 0.034, 0.036]; dip = lambda x, y: y - (sum(h * np.exp(-((x - m) / w) ** 4) for m, w, h in dips) if y > 0.45 + dy else 0)
    G = np.stack([np.array([(x, dip(x, y), z) for x, z in cab.outline(d, U)]) for y, d in zip(ys, ds)])
    cab.hp = lambda y: np.interp(y, ys[:5], ds[:5]); j0 = nc + 2
    for sd in (1, -1):
        pt = np.zeros((8, G.shape[1] - 1), int)
        if q: pt[1:, j0:j0 + 2] = DPR if sd > 0 else DLE
        assert not q or np.allclose(G[2, [j0, j0 + 2], 0], [cab.door[1], cab.door[0]]); c.surf(G[:6] * [1, 1, sd], LAK, flip=sd < 0, parts=pt[:5]); c.surf(G[5:] * [1, 1, sd], WNE, flip=sd < 0, parts=pt[5:])
        if q:  # framuga
            for pw in (0, DPR if sd > 0 else DLE):
                with c.on(pw):
                    for j in (j0, j0 + 2): c.both(np.stack([G[1:6, j], G[[8, 7, 7, 6, 5], j]]) * [1, 1, sd], CIE)
                    c.both(np.stack([G[1, j0:j0 + 3], G[8, j0:j0 + 3]]) * [1, 1, sd], CIE)


def owiewka(c, x0, y0, x1, y1, h0, h1, strz=0.0, poprz=0.045):
    """przednia szyba w chromie (strz: o ile środek wysunięty do przodu, szyba w strzałkę)"""
    for sd in (1, -1): c.tube([(x0 + 0.008, y0 - 0.045, sd * (h0 + 0.004)), (x1, y1, sd * h1)], 0.009, CHR)
    zz = np.linspace(-1, 1, 5); wx = lambda z: strz * (1 - abs(z)); c.tube([(x1 + wx(z), y1, z * h1) for z in zz], 0.007, CHR); c.tube([(x0 + wx(z), y0, z * h0) for z in zz], 0.007, CHR)
    if strz: c.tube([(x0 + strz, y0, 0), (x1 + strz, y1, 0)], 0.006, CHR)
    for a, b in ((-1, 0), (0, 1)) if strz else ((-1, 1),):
        g = [(x0 + wx(a), y0 + 0.003, a * (h0 - 0.004)), (x0 + wx(b), y0 + 0.003, b * (h0 - 0.004)), (x1 + wx(b) + 0.002, y1 - 0.005, b * (h1 - 0.004)), (x1 + wx(a) + 0.002, y1 - 0.005, a * (h1 - 0.004))]; c.quad(*[(x + 0.0025, y, z) for x, y, z in g], SZY); c.quad(*[(x - 0.0025, y, z) for x, y, z in g[::-1]], SZY)


def dach(c, x, y, h, k=1.0):
    """złożony płócienny dach za siedzeniami"""
    for i, (dy, r) in enumerate(((0.0, 0.040), (0.045, 0.032), (0.078, 0.022))): c.tube([(x - 0.022 * i + 0.05 * (abs(z) / h) ** 3, y + dy * k - 0.03 * (abs(z) / h) ** 4, z) for z in np.linspace(-h, h, 13 if c.q else 5)], k * r * np.r_[0.55, np.ones(11 if c.q else 3), 0.55], DAC, 10)


def wydech(c, xs, ha, hb, xa, xb, y=0.430, z1=0.345, sds=(1, -1)):
    """karbowane chromowane rury wychodzące z boku maski"""
    for x in xs:
        t = (x - xa) / (xb - xa); h = ha + (hb - ha) * t ** 0.9; n = 34 if c.q else 7; P = spline([(x, y, h - 0.012), (x - 0.006, y - 0.004, h + 0.030), (x - 0.035, y - 0.060, h + 0.062), (x - 0.075, y - 0.140, max(h + 0.066, z1 - 0.03)), (x - 0.120, 0.180, z1)], n); r = 0.0165 + (0.0022 * (np.arange(n) % 2) if c.q else 0)
        for sd in sds: c.tube(P * [1, 1, sd], r, CHR, 10); c.lathe([(0, 0.024), (0.004, 0.024), (0.006, 0.017)], CHR, (x, y, sd * (h - 0.001)), 'z', 14, out=0) if c.q and sd > 0 else None


def roadster(c):
    cab = Cab(-0.40, 0.24, 0.325, 0.19, 0.500, 0.515, 0.520, [], rr=0.13, wind=0, rear=0, door=(-0.10, 0.17, 0.225)); base(c, 0.95, 0.40, 0.18, 0.57, -0.57, cab, 0.24, 0.83, 0.165, 0.555, 0.545); q = c.q
    otwarte(c, cab, (0.19, 0.17, 0.05, -0.10, -0.26), [(-0.02, 0.14, 0.045)])
    c.box(-0.40, 0.24, -0.29, 0.22, 0.27, 0.29, WNE); deck(c, cab, -0.90, 0.505)
    inside(c, cab, [-0.225], 0.095)
    owiewka(c, 0.217, 0.545, 0.185, 0.725, 0.270, 0.262); dach(c, -0.40, 0.535, 0.30)
    doors(c, type('D', (), dict(line=cab.line, z=cab.z, belt=0.47, sh=0.445))(), [(-0.10, 0.17, -1)]); tyre(c, (0.57 - 0.255, 0.355, 0.368), 0.166, 'z', 0.042, spokes=20) if q else None


def speedster(c):
    """długa maska, karbowane rury, szyba w strzałkę i tył zwężający się jak kadłub łodzi"""
    xa, xr, ha, hr = 0.126, 1.00, 0.318, 0.165; cab = Cab(-0.51, xa + 0.004, 0.330, 0.19, 0.500, 0.515, 0.520, [], rr=0.12, wind=0, rear=0, door=(-0.215, 0.06, 0.225)); base(c, 1.12, 0.415, 0.18, 0.72, -0.62, cab, 0.13, xr, hr, 0.560, 0.555)
    otwarte(c, cab, (0.08, 0.06, -0.06, -0.215, -0.37), [(-0.135, 0.14, 0.050)]); c.box(-0.51, 0.24, -0.29, 0.11, 0.27, 0.29, WNE); deck(c, cab, -1.06, 0.512, 0.20, 0.018); inside(c, cab, [-0.335], -0.015)
    owiewka(c, 0.095, 0.548, 0.040, 0.690, 0.262, 0.235, 0.045); doors(c, type('D', (), dict(line=cab.line, z=cab.z, belt=0.47, sh=0.445))(), [(-0.215, 0.06, -1)]); wydech(c, (0.60, 0.52, 0.44, 0.36), cab.hw - 0.012, hr, xa, xr)
    c.tube(spline([(-0.52, 0.522, 0), (-0.70, 0.515, 0), (-0.88, 0.448, 0), (-1.02, 0.320, 0), (-1.068, 0.215, 0)], 14), 0.0042, CHR, 6)  # grzbiet rufy
    for sd in (1, -1): c.tube([(x, 0.452, sd * (cab.z(0.452) + 0.003)) for x in np.linspace(-0.42, 0.10, 6)], 0.0035, CHR, 6)
    if c.q:
        for z in (-0.16, 0.16): c.lathe([(-0.030, 0.052), (0.0, 0.058), (0.012, 0.050)], WNE, (-0.475, 0.548, z), 'x', 18); c.lathe([(-0.12, 0.006), (-0.08, 0.030), (-0.03, 0.050), (0.0, 0.054)], LAK, (-0.500, 0.545, z), 'x', 18)  # owiewki za głowami


def rama(c, L, wf, wrx, W, wr, xr):
    """odsłonięte podwozie: podłużnice, osie, resory, amortyzatory cierne"""
    for sd in (1, -1):
        c.tube(spline([(-L + 0.02, 0.245, sd * 0.19), (wrx, 0.275, sd * 0.20), (wrx + 0.30, 0.185, sd * 0.24), (wf - 0.35, 0.185, sd * 0.22), (wf - 0.02, 0.235, sd * 0.175), (L - 0.02, 0.215, sd * 0.165)], 18), 0.021, BLO, 8)
        for w in (wf, wrx):
            for k in range(3): u = np.linspace(-1, 1, 9); l = 0.17 - 0.045 * k; c.tube([(w + v * l, wr + 0.012 + 0.038 * (v * l / 0.17) ** 2 - 0.007 * k, sd * 0.215) for v in u], 0.0052, CIE, 6)
            if c.q: c.lathe([(-0.012, 0.030), (0.012, 0.030), (0.014, 0.020), (0.016, 0.001)], CHR, (w - 0.10, 0.262, sd * 0.262), 'z', 16, out=sd); c.tube([(w - 0.10, 0.262, sd * 0.270), (w + 0.01, wr + 0.02, sd * 0.285)], 0.0060, CHR, 6)
    for w, r in ((wf, 0.015), (wrx, 0.022)): c.tube([(w, wr, z) for z in np.linspace(-W + 0.06, W - 0.06, 3)], r, BLO if w == wf else CIE, 8)
    c.lathe([(-0.07, 0.030), (-0.05, 0.062), (0.05, 0.062), (0.07, 0.030)], CIE, (wrx, wr, 0), 'x', 14)


def wyscig(c):
    """odchudzony samochód podwórkowych wyścigów: bez błotników i boków maski, wydech wzdłuż nadwozia, numer na drzwiach"""
    L, W, wr, wf, wrx, xr, hr = 0.95, 0.405, 0.18, 0.57, -0.57, 0.83, 0.155; cab = Cab(-0.40, 0.24, 0.305, 0.19, 0.490, 0.515, 0.520, [], rr=0.13, wind=0, rear=0, door=(-0.10, 0.17, 0.225))
    hood(c, cab.x1 - 0.004, xr, cab.hw - 0.012, hr, 0.548, 0.535, odkryta=True); silnik(c, cab.x1 - 0.004, xr, cab.hw - 0.012, hr, 0.548, 0.535, 8); c.maska = (cab.x1 - 0.004, 0.548, xr, 0.535); radiator(c, xr, hr + 0.012, 0.215, 0.543, bars=17, orn=False); under(c, 0.20, xr - 0.02, 0.10, 0.165, 0.205); rama(c, L, wf, wrx, W, wr, xr)
    otwarte(c, cab, (0.19, 0.17, 0.05, -0.10, -0.26), [(-0.02, 0.14, 0.055)]); c.box(-0.40, 0.21, -0.28, 0.22, 0.27, 0.28, WNE); deck(c, cab, -0.86, 0.505, 0.24, 0.17); inside(c, cab, [-0.225], 0.095)
    cab.lust = 0.150; owiewka(c, 0.205, 0.545, 0.180, 0.635, 0.250, 0.235); doors(c, type('D', (), dict(line=cab.line, z=cab.z, belt=0.47, sh=0.445))(), [(-0.10, 0.17, -1)])
    for sd in (1, -1):  # numer w białym kole, dwa pasy na masce
        c.part = DPR if sd > 0 else DLE; m = (0.035, 0.352); z = sd * (cab.z(0.352) + 0.0030); a = np.linspace(0, 2 * np.pi, 25 if c.q else 9); y = lambda t: m[1] + np.sin(t) * 0.075; e = np.array([(m[0] + np.cos(t) * 0.075, y(t), sd * (cab.z(y(t)) + 0.0030)) for t in a]); c.both(np.stack([np.tile([m[0], m[1], z], (len(a), 1)), e]), BIA)
        for g in ([(-0.030, 0.050), (0.030, 0.050), (0.030, 0.034), (-0.030, 0.034)], [(0.012, 0.036), (0.030, 0.036), (-0.004, -0.050), (-0.022, -0.050)]): g = [(m[0] + sd * u, m[1] + v, sd * (cab.z(m[1] + v) + 0.0048)) for u, v in g]; c.quad(*g, CIE); c.quad(*g[::-1], CIE)
        c.part = 0; c.tube(spline([(0.72, 0.350, sd * 0.150), (0.70, 0.330, sd * 0.235), (0.60, 0.268, sd * 0.300), (0.40, 0.236, sd * 0.322), (-0.10, 0.232, sd * 0.330), (-0.34, 0.235, sd * 0.318)], 16), 0.0185, CHR, 10)
        for x in (0.70, 0.60, 0.50, 0.40): c.tube(spline([(x, 0.372, sd * 0.090), (x - 0.02, 0.358, sd * 0.170), (x - 0.05, 0.290, sd * 0.262), (x - 0.08, 0.258, sd * 0.300)], 9), 0.0125, CHR, 8)
        c.tube([(xr - 0.02, 0.350, sd * 0.16), (xr + 0.01, 0.395, sd * 0.215)], 0.008, CHR, 6)
    lamps(c, xr + 0.050, 0.420, 0.225, 0.052, False, CHR, False)
    with c.on(ZPR): c.tube([(L + 0.010 - 0.05 * abs(t) ** 3, 0.215, t * 0.24) for t in np.linspace(-1, 1, 9)], 0.012, CHR, 8); [c.tube([(L - 0.06, 0.215, z), (L + 0.008, 0.215, z)], 0.009, CHR, 6) for z in (-0.165, 0.165)]; c.box(L + 0.020, 0.235, -0.065, L + 0.024, 0.287, 0.065, BIA)
    with c.on(ZTY): c.tube([(-L - 0.010 + 0.05 * abs(t) ** 3, 0.250, t * 0.24) for t in np.linspace(-1, 1, 9)], 0.012, CHR, 8); [c.tube([(-L + 0.04, 0.245, z), (-L - 0.008, 0.250, z)], 0.009, CHR, 6) for z in (-0.19, 0.19)]; c.box(-L - 0.024, 0.270, -0.065, -L - 0.020, 0.322, 0.065, BIA)
    tails(c, -0.845, 0.300, 0.225)
    if c.q:
        for x in (0.36, 0.72):  # pasy maski z klamrami
            t = (x - 0.236) / (xr - 0.236); h = 0.293 + (hr - 0.293) * t ** 0.9 + 0.003; yt = 0.548 + (0.535 - 0.548) * t; c.tube([(x, yt - 0.085 + 0.088 * np.sin(a), h * np.cos(a) ** 0.75 * np.sign(np.cos(a)) if abs(np.cos(a)) > 1e-6 else 0) for a in np.linspace(0, np.pi / 2, 9)], 0.0050, WNE, 6); c.tube([(x, yt - 0.085 + 0.088 * np.sin(a), -h * np.cos(a) ** 0.75 if abs(np.cos(a)) > 1e-6 else 0) for a in np.linspace(0, np.pi / 2, 9)], 0.0050, WNE, 6)


def phaeton(c):
    """otwarta limuzyna: dwa rzędy, druga szyba przed pasażerami, dwa koła zapasowe w błotnikach"""
    cab = Cab(-1.00, 0.42, 0.365, 0.19, 0.545, 0.560, 0.565, [], rr=0.16, wind=0, rear=0, door=(0.04, 0.36, 0.225)); base(c, 1.36, 0.45, 0.18, 0.88, -0.82, cab, 0.42, 1.20, 0.190, 0.600, 0.585, side_spare=True)
    otwarte(c, cab, (0.38, 0.36, 0.20, 0.04, -0.12, -0.44, -0.62), [(0.16, 0.15, 0.040), (-0.56, 0.16, 0.040)], 0.045); c.box(-0.98, 0.24, -0.33, 0.40, 0.27, 0.33, WNE); deck(c, cab, -1.29, 0.550, 0.20, 0.27); inside(c, cab, [0.0, -0.72], 0.32)
    owiewka(c, 0.395, 0.592, 0.345, 0.790, 0.305, 0.290); dach(c, -1.01, 0.585, 0.325, 1.25)
    c.surf(np.array([[(x, y, z) for z in np.linspace(-0.332, 0.332, 5)] for x, y in ((-0.115, 0.30), (-0.120, 0.570), (-0.135, 0.592), (-0.175, 0.596), (-0.200, 0.580), (-0.205, 0.30))]), WNE, flip=False); owiewka(c, -0.160, 0.610, -0.185, 0.760, 0.285, 0.270)  # przegroda i szyba drugiego rzędu
    cab.line(c, [(-0.10, 0.225), (-0.10, 0.50)]); cab.line(c, [(-0.42, 0.225), (-0.42, 0.50)]); cab.line(c, [(-0.42, 0.225), (-0.10, 0.225)]); doors(c, type('D', (), dict(line=cab.line, z=cab.z, belt=0.515, sh=0.49))(), [(0.04, 0.36, -1)])
    for sd in (1, -1): c.tube([(x, 0.470, sd * (cab.z(0.470) + 0.003)) for x in (0.40, 0.36)] , 0.0035, CHR, 6); c.tube([(x, 0.470, sd * (cab.z(0.470) + 0.003)) for x in np.linspace(0.04, -0.84, 6)], 0.0035, CHR, 6); c.tube([(-0.40 + 0.03, 0.455, sd * (cab.z(0.455) + 0.012)), (-0.40 + 0.085, 0.455, sd * (cab.z(0.455) + 0.012))], 0.0045, CHR, 8); c.lathe([(-0.02, 0.001), (-0.015, 0.02), (0.02, 0.026), (0.024, 0.02), (0.022, 0.001)], CHR, (0.40, 0.620, sd * 0.345), 'x', 14)


def tudor(c):
    """stary pudełkowaty wóz z lat 20.: pionowa szyba, płaski dach, drewniane szprychy, zapas z tyłu"""
    cab = Cab(-0.60, 0.25, 0.318, 0.20, 0.555, 0.775, 0.842, [(-0.02, 0.200), (-0.47, -0.125)], rr=0.045, rf=0.022, lean=0.25, cap=0.055, rear=0.15, door=(-0.06, 0.215, 0.225)).build(c, LAK, DAC); base(c, 0.90, 0.375, 0.17, 0.52, -0.52, cab, 0.25, 0.72, 0.140, 0.545, 0.520)
    cab.band(c, 0.540, 0.550, BLO); cab.band(c, 0.782, 0.790, LAK, 0.005); doors(c, cab, [(-0.06, 0.215, -1)]); inside(c, cab, [-0.140, -0.505], 0.155, zd=-0.130, crank=(0.10,)); kufer(c, -0.800, -0.606, 0.255, 0.490, 0.240); tyre(c, (0.52 - 0.235, 0.345, 0.340), 0.158, 'z', 0.040, white=False, drewno=True)
    if c.q: c.box(0.25, 0.778, -0.30, 0.335, 0.790, 0.30, DAC)


def listwy(c, cab, pion, poziom, xk, part=None, w=0.011, g=0.0075):
    """jasna jesionowa rama na bokach: pion = lista x, poziom = lista y, xk = (tył, przód)"""
    for sd in (1, -1):
        c.part = part(sd) if part else 0
        for y in poziom:
            G = np.array([[(x, y + dy, sd * (cab.z(y + dy) + o)) for x in np.linspace(*xk, 3)] for dy, o in ((-w, 0), (-w * 0.8, g), (w * 0.8, g), (w, 0))]); c.surf(G, DRE, flip=sd > 0)
        for x in pion:
            ys = np.linspace(poziom[0], poziom[-1], 7 if c.q else 3); G = np.array([[(x + dx, y, sd * (cab.z(y) + o)) for y in ys] for dx, o in ((-w, 0), (-w * 0.8, g), (w * 0.8, g), (w, 0))]); c.surf(G, DRE, flip=sd < 0)
    c.part = 0


def kombi(c):
    """kombi z drewnianym nadwoziem: ciemne mahoniowe pola w jasnej ramie, trzy rzędy okien, dwuskrzydłowy tył"""
    L, W = 1.08, 0.42; a0 = c.n; cab = Cab(-0.94, 0.30, 0.350, 0.19, 0.540, 0.755, 0.845, [(-0.02, 0.233), (-0.37, -0.085), (-0.84, -0.44)], rr=0.045, cap=0.07, rear=0.21, door=(-0.045, 0.245, 0.225), back=0.24, wood=DRE).build(c, LAK, DAC); c.mrok.append((a0, c.n, 0.46, DRE)); base(c, L, W, 0.17, 0.62, -0.62, cab, 0.30, 0.90, 0.175)
    g = [0.250, 0.375, 0.527, 0.768]; listwy(c, cab, (-0.060, -0.395, -0.415, -0.655, -0.885), (0.250, 0.375, 0.527), (-0.895, -0.055)); listwy(c, cab, (-0.032, 0.232), (0.250, 0.375, 0.527), (-0.036, 0.236), lambda sd: DPR if sd > 0 else DLE); listwy(c, cab, (), (0.768,), (-0.895, 0.236)); doors(c, cab, [(-0.045, 0.245, -1), (-0.405, -0.050, -1)])
    x = cab.x0
    for sd in (1, -1):  # rama tylnych drzwi
        with c.on(KL2 if sd > 0 else KLA):
            for y in (0.258, 0.385, 0.527): c.box(x - 0.007, y - 0.011, min(sd * 0.006, sd * 0.290), x + 0.002, y + 0.011, max(sd * 0.006, sd * 0.290), DRE)
            for z in (0.017, 0.280): c.box(x - 0.0068, 0.258, min(sd * (z - 0.011), sd * (z + 0.011)), x + 0.002, 0.527, max(sd * (z - 0.011), sd * (z + 0.011)), DRE)
    inside(c, cab, [-0.12, -0.55], 0.20, crank=(0.13, -0.20)); tank(c, -1.00, -0.80, 0.27, 0.16, 0.22); c.klapa = (-0.94, 0.24, -0.94, 0.30)
    if c.q:
        c.box(0.30, 0.763, -0.30, 0.345, 0.777, 0.30, DAC)
        with c.on(KL2): c.box(x - 0.018, 0.445, 0.02, x - 0.006, 0.460, 0.080, CHR)
        for sd in (1, -1): [c.box(x - 0.010, y, sd * 0.310 - 0.014, x + 0.004, y + 0.018, sd * 0.310 + 0.014, CHR) for y in (0.30, 0.50)]
        with c.on(SCH): c.box(-0.925, 0.246, -0.320, -0.620, 0.254, 0.320, DRE)
        tyre(c, (0.62 - 0.245, 0.345, 0.385), 0.158, 'z', 0.042, spokes=20)


def oplyw(c):
    """opływowe coupe z linią dachu spadającą do zderzaka, osłoniętymi tylnymi kołami i dziobem w poziome żebra"""
    xs, Lx = -0.15, 0.85

    def warp(G): G = np.array(G); u = np.clip((xs - G[..., 0]) / Lx, 0, 1.06) ** 2; G[..., 1] = 0.19 + (G[..., 1] - 0.19) * (1 - 0.70 * u); G[..., 2] = G[..., 2] * (1 - 0.24 * u); return G
    cab = Cab(-1.04, 0.36, 0.368, 0.19, 0.550, 0.720, 0.815, [(-0.02, 0.268), (-0.42, -0.105)], rr=0.16, rf=0.045, lean=0.95, cap=0.19, leanr=1.7, rear=0.208, door=(-0.06, 0.28, 0.225), warp=warp, szyba=(13, 15), lid=(9, 12)).build(c, LAK); c.klapa = getattr(cab, 'klapa_', (0, 0, 0, 0))
    base(c, 1.14, 0.435, 0.175, 0.70, -0.62, cab, 0.36, 0.95, 0.185, 0.590, 0.555, nos=True, fartuch=True, zebra=False); doors(c, cab, [(-0.06, 0.28, -1)]); cab.band(c, 0.532, 0.540, CHR, 0.004); inside(c, cab, [-0.105, -0.50], 0.215, crank=(0.16,))
    if c.q:
        with c.on(SCH): c.box(-0.99, 0.250, -0.200, -0.585, 0.262, 0.200, GUM); c.quad((-0.585, 0.262, 0.255), (-0.585, 0.262, -0.255), (-0.585, 0.640, -0.215), (-0.585, 0.640, 0.215), TAP); [c.both(np.array([[(-0.99, 0.262, sd * 0.200), (-0.585, 0.262, sd * 0.235)], [(-0.97, 0.400, sd * 0.195), (-0.585, 0.600, sd * 0.225)]]), TAP) for sd in (1, -1)]
    for i in range(3 if c.q else 0):  # skrzela na masce
        for sd in (1, -1): y = 0.440 - 0.034 * i; c.tube([(x, y, sd * (0.356 + (0.185 - 0.356) * ((x - 0.356) / 0.594) ** 0.9 + 0.003)) for x in np.linspace(0.42 + 0.02 * i, 0.86, 7)], 0.0042, CHR, 6)


def karawan(c, kind='karawan'):
    """długie nadwozie na podwoziu limuzyny: karawan z zasłonami i trumną albo miejski ambulans"""
    amb = kind == 'ambulans'; w2 = (-0.96, -0.62) if amb else (-1.04, -0.26); cab = Cab(-1.20, 0.42, 0.385, 0.19, 0.555, 0.790, 0.905, [(0.09, 0.348), w2], rr=0.055, cap=0.12, rear=0.20, door=(0.04, 0.36, 0.225), back=0.24).build(c, LAK, None if amb else DAC); base(c, 1.36, 0.45, 0.18, 0.88, -0.82, cab, 0.42, 1.20, 0.190, 0.60, 0.585, side_spare=not amb)
    cab.band(c, 0.540, 0.553, CHR if not amb else BLO); cab.band(c, 0.800, 0.809, CHR if not amb else LAK, 0.006); doors(c, cab, [(0.04, 0.36, -1)]); inside(c, cab, [0.0], 0.32, crank=(0.24,)); c.klapa = (-1.20, 0.24, -1.20, 0.33); x = cab.x0; hw = cab.hw - 0.035
    if c.q:
        with c.on(SCH): c.box(-1.185, 0.246, -hw, -0.075, 0.258, hw, DRE)
        with c.on(KL2): c.box(x - 0.014, 0.490, 0.02, x, 0.506, 0.085, CHR)
        for sd in (1, -1): [c.box(x - 0.010, y, sd * 0.345 - 0.014, x + 0.004, y + 0.018, sd * 0.345 + 0.014, CHR) for y in (0.32, 0.52, 0.74)]
        c.box(0.42, 0.805, -0.33, 0.470, 0.819, 0.33, DAC if not amb else LAK)
    if amb:
        for sd in (1, -1):  # czerwony krzyż i matowe szyby
            z = lambda y: sd * (cab.z(y) + 0.0030)
            for x0, x1, y0, y1 in ((-0.425, -0.295, 0.655, 0.700), (-0.3825, -0.3375, 0.6125, 0.7425)): c.surf(np.array([[(x_, y, z(y) + sd * 0.0006 * (y1 - y0 > 0.1)) for x_ in (x0, x1)] for y in (y0, (y0 + y1) / 2, y1)]), CZE, flip=sd > 0)
            if c.q: c.box(w2[0] + 0.01, 0.57, min(sd * 0.344, sd * 0.347), w2[1] - 0.01, 0.70, max(sd * 0.344, sd * 0.347), BIA)
        c.lathe([(0.0, 0.045), (0.012, 0.045), (0.014, 0.036)], CHR, (0.10, 0.900, 0), 'y', 18); c.lathe([(0.012, 0.036), (0.05, 0.034), (0.072, 0.024), (0.082, 0.001)], CZE, (0.10, 0.900, 0), 'y', 18)
        c.lathe([(-0.02, 0.001), (-0.018, 0.022), (0.0, 0.040), (0.024, 0.045), (0.026, 0.040), (0.010, 0.001)], CHR, (1.02, 0.545, 0.300), 'x', 18)  # dzwon
        if c.q:
            with c.on(SCH): c.box(-1.05, 0.300, 0.04, -0.20, 0.335, 0.300, BIA); c.box(-0.38, 0.335, 0.07, -0.22, 0.360, 0.270, BIA); [c.tube([(-1.08, 0.300, z), (-0.17, 0.300, z)], 0.009, CHR, 8) for z in (0.035, 0.305)]; c.box(-1.00, 0.258, -0.33, -0.30, 0.330, -0.12, WNE)
    else:
        for sd in (1, -1):
            for x_ in (0.385,): c.box(x_ - 0.014, 0.612, sd * 0.392 - 0.012, x_ + 0.014, 0.668, sd * 0.392 + 0.012, KLO); c.lathe([(0, 0.020), (0.012, 0.012), (0.028, 0.004), (0.036, 0.001)], CHR, (x_, 0.668, sd * 0.392), 'y', 12); c.lathe([(-0.024, 0.001), (-0.016, 0.008), (0, 0.018)], CHR, (x_, 0.612, sd * 0.392), 'y', 12)  # latarnie powozowe
            if c.q:  # upięte zasłony za szybą
                for m, e in ((w2[1] - 0.01, -1), (w2[0] + 0.01, 1), ((w2[0] + w2[1]) / 2, 0)):
                    n = 15; u = np.linspace(0, 1, n); yy = np.linspace(0.785, 0.560, 9); G = np.array([[(m + (e if e else (u_ * 2 - 1)) * (0.15 if e else 0.10) * (u_ if e else 1) * (1 - 0.72 * np.sin(np.pi * min(1, (0.785 - y) / 0.20)) ** 2 * (0.9 if y > 0.60 else 0.8)), y, sd * (0.340 + 0.006 * np.sin(u_ * 40))) for u_ in u] for y in yy]); c.both(G, WNE)
        if c.q:
            with c.on(SCH):  # trumna na katafalku
                P = [(-1.06, 0.095), (-0.42, 0.135), (-0.22, 0.090)]; ys = [(0.330, 0.90), (0.470, 1.0), (0.482, 1.05), (0.490, 1.05), (0.520, 0.80), (0.530, 0.50), (0.531, 0.0)]; G = np.array([[(-0.64 + (x_ + 0.64) * (0.94 + 0.06 * k if k else 0), y, z_ * k) for x_, z_ in [(-1.06, 0)] + P + [(-0.22, 0)]] for y, k in ys])
                for sd in (1, -1): c.surf(G * [1, 1, sd], DRE, flip=sd > 0); c.tube([(-1.00, 0.415, sd * 0.118), (-0.45, 0.415, sd * 0.150)], 0.0055, CHR, 6)
                c.box(-1.05, 0.258, -0.10, -0.24, 0.330, 0.10, CIE)


def limo(c):
    cab = Cab(-1.12, 0.42, 0.370, 0.19, 0.555, 0.765, 0.875, [(0.09, 0.348), (-0.35, -0.03), (-0.66, -0.41), (-0.92, -0.72)], rr=0.15, rear=0.15, door=(0.04, 0.36, 0.225)).build(c, LAK, DAC); base(c, 1.36, 0.45, 0.18, 0.88, -0.82, cab, 0.42, 1.20, 0.190, 0.60, 0.585, side_spare=True)
    cab.band(c, 0.540, 0.553, CHR); cab.band(c, 0.775, 0.782, LAK, 0.006); doors(c, cab, [(0.04, 0.36, -1), (-0.38, -0.01, 1)]); tank(c, -1.29, -0.95, 0.32, 0.16, 0.24)
    inside(c, cab, [0.0, -0.95], 0.32, crank=(0.24, -0.16)); kufer(c, -1.325, -1.130, 0.255, 0.530, 0.300)
    if c.q:
        c.box(0.42, 0.778, -0.32, 0.465, 0.792, 0.32, DAC)
        for sd in (1, -1): c.lathe([(-0.02, 0.001), (-0.015, 0.02), (0.02, 0.026), (0.024, 0.02), (0.022, 0.001)], CHR, (0.36, 0.60, sd * 0.395), 'x', 14)


def van(c):
    cab = Cab(-0.10, 0.36, 0.375, 0.19, 0.560, 0.800, 0.900, [(0.04, 0.293)], rr=0.02, rear=0, door=(0.00, 0.305, 0.225)).build(c, LAK); base(c, 1.15, 0.47, 0.19, 0.72, -0.68, cab, 0.36, 1.00, 0.185, 0.60, 0.575)
    inside(c, cab, [-0.030], 0.27, crank=(0.20,))
    od_ = len(c.P); b = Cab(-1.10, 0.02, 0.425, 0.20, 0.50, 0.900, 1.010, [], rr=0.05, rf=0.05, tuck=0.0, lean=0.9, cap=0.10, wind=0, rear=0, back=0.24).build(c, LAK, DAC); b.band(c, 0.445, 0.455, BLO); c.q and wytnij(c, (-0.04, 0.04), (-0.350, 0.350), (0.246, 0.868), od_, True); b.band(c, 0.905, 0.917, BLO); doors(c, cab, [(0.00, 0.305, -1)])
    for sd in (1, -1):  # jasne pole na szyld
        z = lambda y: sd * (b.z(y) + 0.003); c.surf(np.array([[(x, y, z(y)) for x in (-0.98, -0.10)] for y in (0.53, 0.67, 0.82)]), BIA, flip=sd > 0)
        if c.q: [c.tube([(x0, y0_, z(y0_)), (x1, y1_, z(y1_))], 0.004, BLO, 6) for x0, y0_, x1, y1_ in ((-0.98, 0.53, -0.10, 0.53), (-0.98, 0.82, -0.10, 0.82), (-0.98, 0.53, -0.98, 0.82), (-0.10, 0.53, -0.10, 0.82))]
    x = -1.10 - 0.002
    if c.q:
        with c.on(SCH): c.box(-1.08, 0.236, -0.405, -0.01, 0.243, 0.405, DRE)
        c.klapa = (-1.10, 0.24, -1.10, 0.36); c.part = KL2; c.box(x - 0.012, 0.50, 0.02, x, 0.52, 0.09, CHR)
        for sd in (1, -1): c.part = KL2 if sd > 0 else KLA; c.box(x - 0.004, 0.62, min(sd * 0.09, sd * 0.27), x + 0.004, 0.82, max(sd * 0.09, sd * 0.27), BLO); c.part = 0; [c.box(x - 0.010, y, sd * 0.36 - 0.02, x, y + 0.02, sd * 0.36 + 0.04, CIE) for y in (0.32, 0.58, 0.84)]


def pickup(c):
    cab = Cab(-0.20, 0.30, 0.355, 0.19, 0.545, 0.755, 0.850, [(0.0, 0.233)], rr=0.06, rear=0.20, door=(-0.035, 0.245, 0.225)).build(c, LAK, DAC); base(c, 1.12, 0.44, 0.18, 0.70, -0.66, cab, 0.30, 0.97, 0.180, 0.585, 0.565); cab.band(c, 0.530, 0.543, BLO); doors(c, cab, [(-0.035, 0.245, -1)])
    inside(c, cab, [-0.115], 0.205, crank=(0.14,)); x0, x1, h = -1.10, -0.215, 0.385
    for k in range(9 if c.q else 1): w = 2 * h / (9 if c.q else 1); c.box(x0, 0.415, -h + w * k + 0.0015, x1, 0.432, -h + w * (k + 1) - 0.0015, DRE)
    c.box(x0, 0.36, -h, x1, 0.413, h, CIE)
    for sd in (1, -1):
        c.box(x0, 0.40, min(sd * h, sd * (h + 0.014)), x1, 0.585, max(sd * h, sd * (h + 0.014)), LAK); c.tube([(x0, 0.590, sd * (h + 0.007)), (x1, 0.590, sd * (h + 0.007))], 0.013, LAK, 8)
        for x in np.linspace(x0 + 0.06, x1 - 0.06, 5): c.box(x - 0.012, 0.40, min(sd * (h + 0.014), sd * (h + 0.024)), x + 0.012, 0.58, max(sd * (h + 0.014), sd * (h + 0.024)), LAK)
    with c.on(KLA): c.box(x0 - 0.014, 0.40, -h, x0, 0.585, h, LAK)
    c.klapa = (x0 - 0.007, 0.40, x0 - 0.007, h); c.box(x1, 0.40, -h, x1 + 0.014, 0.60, h, LAK)
    for x, z, s, hh in ((-0.88, -0.20, 0.13, 0.21), (-0.88, 0.12, 0.12, 0.17), (-0.52, 0.16, 0.14, 0.23)):  # skrzynki
        for k in range(4): c.box(x - s, 0.432 + hh * k / 4 + 0.003, z - s, x + s, 0.432 + hh * (k + 1) / 4 - 0.003, z + s, DRE)
        for a in (-1, 1): c.box(x + a * s * 0.72 - 0.012, 0.432, z - s - 0.005, x + a * s * 0.72 + 0.012, 0.432 + hh, z + s + 0.005, DRE)
    c.lathe([(0.0, 0.001), (0.0, 0.085), (0.05, 0.098), (0.14, 0.104), (0.23, 0.098), (0.28, 0.085), (0.2805, 0.083), (0.276, 0.080), (0.275, 0.001)], DRE, (-0.42, 0.432, -0.18), 'y', 20)
    [c.lathe([(y, r), (y + 0.022, r)], CIE, (-0.42, 0.432, -0.18), 'y', 20) for y, r in ((0.035, 0.099), (0.21, 0.102))]


# ---------------------------------------------------------------- ciężarówki: budowane w skali osobówek, potem powiększone SK razy
SK = 1.22


def heavy(c, dach=None):
    """podwozie, kabina i przód ciężarówki; skrzynię dostawia każdy typ osobno (od x = 0.02 do -1.28, podłoga na 0.50)"""
    W, xr, hr, wf, wrx, yh, yr = 0.455, 1.06, 0.185, 0.89, -0.74, 0.595, 0.585; cab = Cab(0.06, 0.50, 0.355, 0.22, 0.555, 0.785, 0.880, [(0.12, 0.429)], rr=0.03, rear=0.20, door=(0.10, 0.44, 0.255)).build(c, LAK, dach)
    hood(c, cab.x1 - 0.004, xr, cab.hw - 0.015, hr, yh, yr, 0.22); silnik(c, cab.x1 - 0.004, xr, cab.hw - 0.015, hr, yh, yr, 6); c.maska = (cab.x1 - 0.004, yh, xr, yr); radiator(c, xr, hr + 0.012, 0.20, yr + 0.008, bars=13, orn=False)
    b = cab.hw - 0.02; w = wf; r = 1.147
    fender(c, [(w + 0.285, 0.230), (w + 0.275, 0.310), (w + 0.225, 0.375 * r), (w + 0.10, 0.425 * r), (w - 0.05, 0.425 * r), (w - 0.19, 0.350 * r), (w - 0.30, 0.260), (w - 0.40, 0.185), (w - 0.48, 0.160)], [hr + 0.03, hr - 0.01, hr - 0.01, hr + 0.02, hr + 0.06, b, b], [W - 0.05, W - 0.005, W, W, W, W, W])
    board(c, 0.06, wf - 0.46, b - 0.01, W); under(c, 0.40, xr - 0.03, hr, 0.17, 0.26); cab.band(c, 0.540, 0.552, BLO); doors(c, cab, [(0.10, 0.44, -1)], 0.255); inside(c, cab, [0.13], 0.405, crank=(0.30,), up=0.045)
    c.surf(np.array([[(x, y, z) for z in np.linspace(-hr, hr, 5)] for x, y in ((xr + 0.02, 0.22), (xr + 0.06, 0.19), (1.20, 0.18))]), BLO, flip=True); lamps(c, xr + 0.035, 0.490, W - 0.150)
    with c.on(ZPR): bumper(c, 1.275, W, 1, (0.215,)); c.box(1.275, 0.245, -0.070, 1.280, 0.301, 0.070, BIA)
    # rama, resory, most z wałem, osłony
    for sd in (1, -1):
        a, d = sorted((sd * 0.165, sd * 0.205)); c.box(-1.26, 0.315, a, 0.035, 0.375, d, CIE); c.box(0.015, 0.182, a, 0.055, 0.375, d, CIE); c.box(0.055, 0.182, a, 1.02, 0.236, d, CIE); a, d = sorted((sd * 0.195, sd * 0.235))
        for k in range(4 if c.q else 1): c.box(wrx - 0.22 + 0.045 * k, 0.268 - 0.012 * k, a, wrx + 0.22 - 0.045 * k, 0.279 - 0.012 * k, d, CIE)
        a, d = sorted((sd * 0.250, sd * 0.440)); c.box(wrx - 0.325, 0.110, a, wrx - 0.315, 0.440, d, GUM)
    c.lathe([(-0.40, 0.030), (-0.10, 0.034), (-0.05, 0.075), (0.0, 0.088), (0.05, 0.075), (0.10, 0.034), (0.40, 0.030)], CIE, (wrx, 0.200, 0), 'z', 18); c.tube([(wrx + 0.06, 0.215, 0), (0.45, 0.285, 0)], 0.022, CIE, 8)
    # zbiornik paliwa po lewej, skrzynka narzędziowa po prawej
    zb = -0.345; c.lathe([(-0.150, 0.001), (-0.149, 0.060), (-0.140, 0.074), (-0.130, 0.078), (0.130, 0.078), (0.140, 0.074), (0.149, 0.060), (0.150, 0.001)], BLO, (-0.150, 0.300, zb), 'x', 26)
    for x in (-0.24, -0.06): c.lathe([(-0.010, 0.0785), (-0.010, 0.0815), (0.010, 0.0815), (0.010, 0.0785)], CHR, (x, 0.300, zb), 'x', 26)
    c.box(-0.29, 0.235, 0.255, -0.01, 0.375, 0.420, BLO); c.box(-0.165, 0.300, 0.420, -0.135, 0.330, 0.427, CHR)
    tails(c, -1.275, 0.350, 0.385); c.box(-1.284, 0.345, -0.070, -1.279, 0.401, 0.070, BIA); c.box(-1.272, 0.330, -0.40, -1.262, 0.372, 0.40, CIE)
    if c.q:
        for x in np.linspace(-1.20, -0.06, 7): c.box(x - 0.018, 0.376, -0.44, x + 0.018, 0.450, 0.44, CIE)  # poprzeczki pod podłogą
        c.tube([(0.53, 0.70, -0.375), (0.545, 0.735, -0.44)], 0.004, CHR, 6); c.lathe([(-0.006, 0.001), (-0.005, 0.028), (0.0, 0.032), (0.004, 0.030)], CHR, (0.545, 0.745, -0.45), 'x', 16)  # lusterko
        c.box(0.50, 0.792, -0.29, 0.540, 0.806, 0.29, DAC)
    return cab


def deski(c, x0, x1, hw, y0, y1, n, slot=DRE):
    n = n if c.q else 1; w = 2 * hw / n
    for k in range(n): c.box(x0, y0, -hw + w * k + 0.0015, x1, y1, -hw + w * (k + 1) - 0.0015, slot)


def truck(c):
    """skrzyniowa: podłoga z desek, kłonice i burty z listew, tylna burta opuszczana"""
    heavy(c); x0, x1, h, y = -1.28, 0.02, 0.455, 0.500; deski(c, x0, x1, h, y - 0.020, y, 12); c.box(x0, 0.450, -h, x1, y - 0.021, h, CIE)
    for sd in (1, -1):
        a, b = sorted((sd * h, sd * (h + 0.012))); c.box(x0, 0.445, a, x1, 0.512, b, LAK)
        for k in range(4 if c.q else 1): c.box(x0 + 0.012, y + 0.020 + k * 0.078, *(sorted((sd * (h - 0.026), sd * (h - 0.015)))[0],), x1 - 0.004, y + (0.075 + k * 0.078 if c.q else 0.309), max(sd * (h - 0.026), sd * (h - 0.015)), DRE)
        a, b = sorted((sd * (h - 0.015), sd * (h + 0.004)))
        for x in np.linspace(x0 + 0.030, x1 - 0.030, 7): c.box(x - 0.014, 0.500, a, x + 0.014, 0.822, b, DRE); c.box(x - 0.017, 0.462, min(sd * (h + 0.010), sd * (h + 0.018)), x + 0.017, 0.520, max(sd * (h + 0.010), sd * (h + 0.018)), CIE)
    for k in range(5 if c.q else 1): c.box(x1 - 0.012, y + 0.010 + k * 0.078, -h + 0.03, x1, y + (0.070 + k * 0.078 if c.q else 0.385), h - 0.03, DRE)
    for z in np.linspace(-h + 0.05, h - 0.05, 5): c.box(x1, 0.480, z - 0.014, x1 + 0.016, 0.895, z + 0.014, DRE)
    with c.on(KLA):
        for k in range(4 if c.q else 1): c.box(x0 - 0.010, y + 0.012 + k * 0.078, -h + 0.03, x0 + 0.001, y + (0.067 + k * 0.078 if c.q else 0.301), h - 0.03, DRE)
        for z in np.linspace(-h + 0.10, h - 0.10, 4): c.box(x0 - 0.024, 0.495, z - 0.014, x0 - 0.010, 0.815, z + 0.014, DRE); c.box(x0 - 0.028, 0.488, z - 0.018, x0 - 0.008, 0.520, z + 0.018, CIE)
    c.klapa = (x0 - 0.010, 0.496, x0 - 0.010, h)


def coal(c):
    """węglarka: stalowa skrzynia z żebrami i kopą węgla"""
    heavy(c); x0, x1, h, y = -1.28, 0.02, 0.445, 0.500; c.box(x0, 0.450, -h + 0.02, x1, y, h - 0.02, CIE); t = 0.010
    for sd in (1, -1):
        G = lambda e: np.array([[(x, yy, sd * (z + e)) for x in (x0, x1)] for yy, z in ((0.500, h - 0.045), (0.560, h - 0.004), (0.800, h))]); c.surf(G(0), LAK, flip=sd > 0); c.surf(G(-t), LAK, flip=sd < 0); a, b = sorted((sd * (h - 0.016), sd * (h + 0.012))); c.box(x0, 0.800, a, x1, 0.820, b, LAK)
        for x in np.linspace(x0 + 0.02, x1 - 0.02, 7): a, b = sorted((sd * (h - 0.002), sd * (h + 0.018))); c.box(x - 0.016, 0.560, a, x + 0.016, 0.803, b, LAK)
    c.box(x1 - 0.012, 0.500, -h, x1, 0.915, h, LAK); c.box(x1 - 0.012, 0.903, -h, x1 + 0.10, 0.915, h, LAK)
    with c.on(KLA): c.box(x0 - 0.014, 0.500, -h + 0.01, x0, 0.815, h - 0.01, LAK); [c.box(x0 - 0.028, 0.505, z - 0.016, x0 - 0.012, 0.812, z + 0.016, LAK) for z in (-0.32, -0.11, 0.11, 0.32)]
    c.klapa = (x0 - 0.007, 0.500, x0 - 0.007, h)
    n, m = (46, 30) if c.q else (12, 8); rng = np.random.default_rng(4); X, Z = np.meshgrid(np.linspace(x0 + 0.006, x1 - 0.014, n), np.linspace(-h + 0.012, h - 0.012, m), indexing='ij'); d = np.minimum(np.minimum(X - x0, x1 - X) / 0.26, (h - np.abs(Z)) / 0.24).clip(0, 1)
    H = 0.690 + 0.165 * np.sin(d * np.pi / 2) ** 1.1 * (0.86 + 0.14 * np.sin(X * 7 + 1)); e = rng.random((n, m)); j = (d > 0.03) * 1.0; X = X + (rng.random((n, m)) - 0.5) * 0.012 * j; Z = Z + (rng.random((n, m)) - 0.5) * 0.012 * j; H = H + (e - 0.5) * 0.034 * j
    P = np.stack([X, H, Z], -1); i, k = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij'); q = (i * m + k).ravel(); F = np.r_[np.c_[q, q + 1, q + m + 1], np.c_[q, q + m + 1, q + m]]; V = P.reshape(-1, 3)[F].reshape(-1, 3); N = np.cross(V[1::3] - V[::3], V[2::3] - V[::3]); N /= np.linalg.norm(N, axis=1, keepdims=True); c.add(V, np.repeat(N, 3, 0), np.arange(len(V)).reshape(-1, 3), GUM)  # bryłki: ostre ścianki


def tanker(c):
    """cysterna: eliptyczny zbiornik, włazy, pomost, zawory z tyłu"""
    heavy(c); x0, x1, yc, ry, rz = -1.235, 0.005, 0.735, 0.215, 0.375; n = 40 if c.q else 12; a = np.linspace(0, 2 * np.pi, n + 1); pr = [(0, 0.001), (0.004, 0.45), (0.014, 0.75), (0.034, 0.93), (0.060, 0.99), (0.080, 1.0)]; X = [(x0 + u, r) for u, r in pr] + [(x0 + (x1 - x0) * k / 4, 1.0) for k in (1, 2, 3)] + [(x1 - u, r) for u, r in pr[::-1]]
    G = np.array([[(x, yc + ry * r * np.cos(t), rz * r * np.sin(t)) for t in a] for x, r in X]); du, dv = np.gradient(G, axis=0), np.gradient(G, axis=1); f = (np.cross(du, dv)[8, 0] * [0, 1, 0]).sum() < 0; c.surf(G, LAK, flip=f, wrap=True)
    for x in (x0 + 0.085, -0.82, -0.41, x1 - 0.085):
        B = np.array([[(x + u, yc + (ry + e) * np.cos(t), (rz + e) * np.sin(t)) for t in a] for u, e in ((-0.012, 0.0), (-0.011, 0.005), (0.011, 0.005), (0.012, 0.0))]); c.surf(B, CHR if c.q else LAK, flip=f, wrap=True)
    for x in (-1.02, -0.615, -0.21): c.lathe([(-0.02, 0.085), (0.030, 0.085), (0.034, 0.093), (0.044, 0.093), (0.050, 0.080), (0.062, 0.030), (0.064, 0.001)], LAK, (x, yc + ry - 0.004, 0), 'y', 22); c.lathe([(0.060, 0.016), (0.078, 0.016), (0.080, 0.001)], CHR, (x, yc + ry - 0.004, 0), 'y', 12)
    c.box(x0 + 0.05, 0.450, -0.30, x1 - 0.03, 0.535, 0.30, CIE)
    for sd in (1, -1):
        a_, b_ = sorted((sd * 0.330, sd * 0.445)); c.box(x0 + 0.04, 0.470, a_, x1, 0.486, b_, BLO); c.tube([(x0 + 0.06, yc + 0.05, sd * (rz + 0.022)), (x1 - 0.06, yc + 0.05, sd * (rz + 0.022))], 0.007, CHR, 8)  # pomost i poręcz
        a_, b_ = sorted((sd * (rz - 0.02), sd * (rz + 0.010))); c.box(-1.02, 0.625, a_, -0.20, 0.765, b_, BLO); a_, b_ = sorted((sd * (rz + 0.010), sd * (rz + 0.0115))); c.box(-1.01, 0.633, a_, -0.21, 0.757, b_, BIA)  # tablica z nazwą firmy
        a_, b_ = sorted((sd * 0.30, sd * 0.435)); c.box(-1.265, 0.440, a_, -1.05, 0.470, b_, BLO)
    for z in (-0.16, 0.0, 0.16): c.lathe([(-0.045, 0.030), (-0.040, 0.034), (-0.030, 0.034), (-0.026, 0.024), (0.05, 0.024)], CHR, (-1.255, 0.500, z), 'x', 14); c.tube([(-1.262, 0.545, z), (-1.262, 0.575, z)], 0.005, CHR, 6)
    with c.on(KLA): c.box(-1.300, 0.410, -0.27, -1.292, 0.470, 0.27, BLO); c.box(-1.306, 0.448, -0.03, -1.300, 0.460, 0.03, CHR)
    if c.q:
        with c.on(SCH): c.box(-1.290, 0.405, -0.27, -1.06, 0.411, 0.27, CIE)
    c.klapa = (-1.296, 0.410, -1.296, 0.27); lx = x0 + 0.02  # drabinka
    if c.q:
        for z in (0.22, 0.33): c.tube([(lx - 0.045, 0.45, z), (lx - 0.035, 0.80, z), (lx + 0.03, 0.965, z - 0.10)], 0.006, CHR, 6)
        for k in range(6): c.tube([(lx - 0.045 + 0.002 * k, 0.50 + 0.062 * k, 0.22), (lx - 0.045 + 0.002 * k, 0.50 + 0.062 * k, 0.33)], 0.005, CHR, 6)


def furgon(c):
    """ciężarówka meblowa: wysokie pudło, dwuskrzydłowe drzwi z tyłu, pole na szyld"""
    heavy(c); b = Cab(-1.28, 0.03, 0.455, 0.44, 0.720, 1.075, 1.170, [], rr=0.03, rf=0.04, tuck=0.0, lean=0.9, cap=0.10, wind=0, rear=0, back=0.505).build(c, LAK, DAC); b.band(c, 0.462, 0.480, BLO); b.band(c, 1.080, 1.094, BLO)
    for sd in (1, -1):
        z = lambda y: sd * (b.z(y) + 0.003); c.surf(np.array([[(x, y, z(y)) for x in (-1.16, -0.10)] for y in (0.64, 0.68, 0.72, 0.733, 0.80, 0.90, 0.98)]), BIA, flip=sd > 0)
        if c.q: [c.tube([(x_, y_, z(y_)), (x2, y2, z(y2))], 0.004, BLO, 6) for x_, y_, x2, y2 in ((-1.16, 0.64, -0.10, 0.64), (-1.16, 0.98, -0.10, 0.98), (-1.16, 0.64, -1.16, 0.98), (-0.10, 0.64, -0.10, 0.98))]
    x = -1.282
    if c.q:
        with c.on(SCH): c.box(-1.26, 0.500, -0.44, 0.01, 0.507, 0.44, DRE)
        c.part = KL2; c.box(x - 0.012, 0.74, 0.02, x, 0.76, 0.09, CHR)
        for sd in (1, -1): c.part = 0; [c.box(x - 0.010, y, sd * 0.40 - 0.02, x, y + 0.02, sd * 0.40 + 0.04, CIE) for y in (0.60, 0.80, 1.00)]
        c.part = 0; c.box(-1.335, 0.330, -0.20, -1.28, 0.345, 0.20, CIE)
    c.klapa = (-1.28, 0.505, -1.28, 0.39)


# ---------------------------------------------------------------- wlew paliwa: ramka, szyjka i klapka na zawiasie, na lewym boku
WLEW = {'SEDAN': (-0.665, 0.478), 'TAXI': (-0.665, 0.478), 'POLICE': (-0.665, 0.478), 'COUPE': (-0.44, 0.452), 'ROADSTER': (-0.44, 0.440), 'LIMO': (-0.84, 0.500), 'VAN': (-0.24, 0.400), 'PICKUP': (-0.095, 0.430), 'TRUCK': (-0.183, 0.372), 'COAL': (-0.183, 0.372), 'TANKER': (-0.183, 0.372), 'BOXTRUCK': (-0.183, 0.372), 'TUDOR': (-0.42, 0.500), 'KOMBI': (-0.76, 0.455), 'OPLYW': (-0.52, 0.470), 'SPEEDSTER': (-0.40, 0.435), 'WYSCIG': (-0.47, 0.430), 'PHAETON': (-0.87, 0.500), 'KARAWAN': (-1.02, 0.490), 'AMBULANS': (-1.02, 0.490)}


def wlew(c, name):
    import trimesh
    x, y = WLEW[name]; P, N, F, S = c.done(); ok = ~np.isin(S[F[:, 0]] % 16, [SZY]) & ~np.isin(S[F[:, 0]] // 16, [SIL, SCH]); m = trimesh.Trimesh(P, F[ok], process=False); h, _, t = m.ray.intersects_location([[x, y, -3.0]], [[0, 0, 1.0]], multiple_hits=False); o = h[0]; w = np.cross(*(m.triangles[t[0]][1:] - m.triangles[t[0]][0])); w /= np.linalg.norm(w)
    w *= np.sign(-w[2]); w[0] = 0; w /= np.linalg.norm(w); u = np.array([-1.0, 0, 0]); v = np.cross(w, u); L = Car(True)
    L.lathe([(-0.010, 0.0350), (0.002, 0.0350), (0.0055, 0.0330), (0.0065, 0.0310), (0.0055, 0.0295), (0.0005, 0.0290)], LAK, ax='z', seg=30); L.lathe([(0.0014, 0.0291), (0.0012, 0.0155)], CIE, ax='z', seg=26, out=1)
    L.lathe([(0.0005, 0.0165), (0.0070, 0.0160), (0.0080, 0.0150), (0.0075, 0.0138), (0.0022, 0.0135)], CHR, ax='z', seg=24); L.lathe([(0.0023, 0.0136), (0.0023, 0.0002)], GUM, ax='z', seg=20, out=1)
    with L.on(WLE):
        L.lathe([(0.0050, 0.0285), (0.0072, 0.0283), (0.0086, 0.0265), (0.0096, 0.0150), (0.0098, 0.0002)], LAK, ax='z', seg=30, out=1); L.lathe([(0.0049, 0.0002), (0.0049, 0.0285)], CIE, ax='z', seg=26, out=-1)
        L.tube([(-0.0305, k, 0.0065) for k in (-0.012, 0.0, 0.012)], 0.0032, CHR, 8); L.lathe([(0.0080, 0.0045), (0.0125, 0.0050), (0.0135, 0.0040), (0.0137, 0.0002)], CHR, (0.021, 0, 0), 'z', 14, out=1)
    for k in range(len(L.P)):
        c.P.append(o + L.P[k] @ np.stack([u, v, w])); c.N.append(L.N[k] @ np.stack([u, v, w])); c.F.append(L.F[k] + c.n); c.S.append(L.S[k])
    c.n += L.n; c.wlew = (o[0], o[1], o[2], np.arctan2(w[1], -w[2]))


BIODRA = {'COUPE': 0.345, 'LIMO': 0.372, 'VAN': 0.372}  # wysokość bioder kierowcy, gdy inna niż 3,7 cm (0.037) nad siedziskiem


def bio(n, c): return BIODRA.get(n, 0.362 + c.kab[1] if n not in HEAVY else 0.402)


def kokpit_(n):
    def f(c): h = Car(True); h.skala = c.skala; h.nm = n; MODELS[n](h); h.bio = bio(n, h); KP.kokpit(c, h, WN.W[n]); c.maska = c.klapa = (0, 0, 0, 0)
    return f


KIERY = ('BANJO', 'PROSTA', 'CIEZ', 'STARA', 'SPORT', 'SZNUR', 'LUKS', 'DECO')
MODELS = {'SEDAN': sedan, 'COUPE': coupe, 'ROADSTER': roadster, 'LIMO': limo, 'TAXI': lambda c: sedan(c, 'taxi'), 'POLICE': lambda c: sedan(c, 'police'), 'VAN': van, 'PICKUP': pickup, 'TRUCK': truck, 'COAL': coal, 'TANKER': tanker, 'BOXTRUCK': furgon, 'TUDOR': tudor, 'KOMBI': kombi, 'OPLYW': oplyw, 'SPEEDSTER': speedster, 'WYSCIG': wyscig, 'PHAETON': phaeton, 'KARAWAN': karawan, 'AMBULANS': lambda c: karawan(c, 'ambulans'), **{'KIER_' + k: (lambda t: lambda c: steering(c, t))(k) for k in KIERY}, 'KOLO': lambda c: tyre(c, (0, 0, 0), 0.17), 'KOLO2': lambda c: tyre(c, (0, 0, 0), 0.17, wire=False, white=False), 'KOLO3': lambda c: tyre(c, (0, 0, 0), 0.17, white=False, drewno=True)}
for _n, _f in list(MODELS.items()):
    if _n in BIODRA: MODELS[_n] = (lambda f, b: lambda c: (setattr(c, 'bio_', b), f(c))[1])(_f, BIODRA[_n])
MODELS.update({'D_' + n: kokpit_(n) for n in ('SEDAN', 'COUPE', 'ROADSTER', 'LIMO', 'TAXI', 'POLICE', 'VAN', 'PICKUP', 'TRUCK', 'TUDOR', 'KOMBI', 'OPLYW', 'SPEEDSTER', 'WYSCIG', 'PHAETON', 'KARAWAN', 'COAL', 'AMBULANS')})
DOORS = {'SEDAN': (-0.045, 0.245, 0.225, 0.345), 'COUPE': (-0.11, 0.215, 0.225, 0.335), 'ROADSTER': (-0.10, 0.17, 0.225, 0.325), 'LIMO': (0.04, 0.36, 0.225, 0.370), 'VAN': (0.0, 0.305, 0.225, 0.375), 'PICKUP': (-0.035, 0.245, 0.225, 0.355)}; DOORS['TAXI'] = DOORS['POLICE'] = DOORS['SEDAN']; HEAVY = ('TRUCK', 'COAL', 'TANKER', 'BOXTRUCK'); DOORS.update({k: tuple(SK * v for v in (0.10, 0.44, 0.255, 0.355)) for k in HEAVY}); DOORS.update({'TUDOR': (-0.06, 0.215, 0.225, 0.318), 'KOMBI': (-0.045, 0.245, 0.225, 0.350), 'OPLYW': (-0.06, 0.28, 0.225, 0.368), 'SPEEDSTER': (-0.215, 0.06, 0.225, 0.330), 'WYSCIG': (-0.10, 0.17, 0.225, 0.305), 'PHAETON': (0.04, 0.36, 0.225, 0.365), 'KARAWAN': (0.04, 0.36, 0.225, 0.385), 'AMBULANS': (0.04, 0.36, 0.225, 0.385)})  # tył, przód (zawias), dół, bok
DIM = {'SEDAN': (0.42, 0.17, 0.62, -0.62), 'COUPE': (0.41, 0.17, 0.58, -0.58), 'ROADSTER': (0.40, 0.18, 0.57, -0.57), 'LIMO': (0.45, 0.18, 0.88, -0.82), 'TAXI': (0.42, 0.17, 0.62, -0.62), 'POLICE': (0.42, 0.17, 0.62, -0.62), 'VAN': (0.47, 0.19, 0.72, -0.68), 'PICKUP': (0.44, 0.18, 0.70, -0.66)}; DIM.update({k: tuple(SK * v for v in (0.455, 0.195, 0.89, -0.74)) for k in HEAVY}); DIM.update({'TUDOR': (0.375, 0.17, 0.52, -0.52), 'KOMBI': (0.42, 0.17, 0.62, -0.62), 'OPLYW': (0.435, 0.175, 0.70, -0.62), 'SPEEDSTER': (0.415, 0.18, 0.72, -0.62), 'WYSCIG': (0.405, 0.18, 0.57, -0.57), 'PHAETON': (0.45, 0.18, 0.88, -0.82), 'KARAWAN': (0.45, 0.18, 0.88, -0.82), 'AMBULANS': (0.45, 0.18, 0.88, -0.82)})


def ao(P, N, F, wheels, rays=56, far=0.55, at=None):
    """zacienienie otoczenia w wierzchołkach (z ziemią i kołami)"""
    import trimesh
    V, T = [P], [F]; n = len(P)
    for w in wheels: V.append(w[0]); T.append(w[1] + n); n += len(w[0])
    V.append(np.array([[-4, 0, -4], [4, 0, -4], [4, 0, 4], [-4, 0, 4]], float)); T.append(np.array([[0, 1, 2], [0, 2, 3]]) + n); m = trimesh.Trimesh(np.concatenate(V), np.concatenate(T), process=False)
    if at is not None: P, N = P[at], N[at]
    i = np.arange(rays) + 0.5; ph, ct = i * 2.399963, np.sqrt(1 - i / rays); st = np.sqrt(1 - ct ** 2); a = np.where(np.abs(N[:, :1]) > 0.7, [[0, 1.0, 0]], [[1.0, 0, 0]]); t = np.cross(N, a); t /= np.linalg.norm(t, axis=1, keepdims=True); b = np.cross(N, t); o = np.zeros(len(P))
    for k in range(rays):
        d = t * st[k] * np.cos(ph[k]) + b * st[k] * np.sin(ph[k]) + N * ct[k]; l, r, _ = m.ray.intersects_location(P + N * 0.0025, d, multiple_hits=False); h = np.full(len(P), 9.0); h[r] = np.linalg.norm(l - P[r], axis=1); o += np.clip(h / far, 0, 1)
    return o / rays


def make(name, q):
    c = Car(q); c.nm = name.replace('D_', ''); c.skala = SK if c.nm in HEAVY else 1.0; MODELS[name](c)
    if q and hasattr(c, 'kab') and name[:2] != 'D_': wneka(c, c.cab)
    if name.replace('D_', '') in HEAVY: c.P = [p * SK for p in c.P]; c.maska, c.klapa = (tuple(SK * v for v in t) for t in (c.maska, c.klapa))
    if q and name in WLEW: wlew(c, name)
    P, N, F, S = c.done(); PT, S = S // 16, S % 16; wh = []; b = ~(np.linalg.norm(N, axis=1) > 0.5)
    if b.any():  # środki wachlarzy: normalna z przyległej ścianki
        g = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-12); M = np.zeros_like(P); [np.add.at(M, F[:, k], g) for k in range(3)]; M /= np.maximum(np.linalg.norm(M, axis=1, keepdims=True), 1e-9); N[b] = np.where(np.linalg.norm(M[b], axis=1, keepdims=True) > 0.5, M[b], [0, 1.0, 0])
    if name in DIM:
        W, wr, wf, wrx = DIM[name]; t = np.linspace(0, 2 * np.pi, 17); g = [(np.cos(a) * wr, np.sin(a) * wr) for a in t]; Q = np.array([(x, y, z) for z in (-0.05, 0.05) for x, y in g]); f = np.array([[k, k + 1, k + 18] for k in range(16)] + [[k, k + 18, k + 17] for k in range(16)])
        wh = [(Q + [x, wr, z], f) for x in (wf, wrx) for z in (W - 0.04, 0.04 - W)]
        ok, fp = S[F[:, 0]] != SZY, PT[F[:, 0]]; ok |= fp == SIL; A = ao(P, N, F[ok & (fp != SIL)], wh)
        for grp, bez in ((SIL, (MLE, MPR)), (SCH, (KLA, KL2))):  # wnętrze maski i bagażnika widać tylko po otwarciu
            w = PT == grp
            if w.any(): A[w] = ao(P, N, F[ok & ~np.isin(fp, bez)], wh, at=w)
    elif name[:2] == 'D_': k = SK if name[2:] in HEAVY else 1.0; A = 0.25 + 0.75 * ao(P, N, F, [(c.extra[0] * k, c.extra[1])], far=0.22)
    else: A = np.ones(len(P)) if name[:5] == 'KIER_' else ao(P, N, F, []) * 0.5 + 0.5
    for a_, b_, k_, s_ in c.mrok: w = np.zeros(len(P), bool); w[a_:b_] = True; A = np.where(w & (S == s_), A * k_, A)  # ciemniejsza odmiana materiału (mahoń)
    A = np.where(S == BIA, np.maximum(A, 0.7), A)  # pola na szyldy: narożniki leżą pod listwą
    K = np.round(np.c_[P * 8192, N * 100, S + 16 * PT, A * 60]).astype(int); _, i, inv = np.unique(K, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); F = inv[F]; F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
    if 0:  # zawiasy dla gry: patrz dane()
        d = DOORS[name]; print('ZAW %s {%.3ff, %.3ff, %.3ff, %.3ff}, {%.3ff, %.3ff, %.3ff, %.3ff}, {%.3ff, %.3ff, %.3ff, %.3ff}' % ((name,) + tuple(d) + tuple(c.maska) + tuple(c.klapa)), 'WLW {%.3ff, %.3ff, %.3ff, %.2ff}' % c.wlew, flush=True)
    return name + ('' if q else '_L'), P[i], N[i], F, S[i] + 16 * PT[i], A[i]


def job(a): return make(*a)




def zeg_dane(n):
    """miejsca zegarów i napisów w kokpicie modelu n, w układzie auta"""
    c = Car(True); c.nm = n; c.skala = k = SK if n in HEAVY else 1.0; MODELS['D_' + n](c); return [(a[0], *(v * k for v in a[1:5]), a[5]) for a in c.zeg], [(a[0], *(v * k for v in a[1:5]), a[5]) for a in c.etyk]


def dane(out):
    """src/auta_dane.h: wszystko, co gra musi wiedzieć o kształcie auta (zawiasy, wlew, kabina, klamka, próg), prosto z modeli"""
    ns = [n for n in MODELS if n in DOORS]; KZ = {n: zeg_dane(n) for n in dict.fromkeys(WN.D_OF.get(n, n) for n in ns)}; T = {k: [] for k in ('HINGE', 'FILLER', 'CAB', 'DOORP', 'DESK', 'LUSTRO', 'KOKPIT')}; f = lambda *v: '{' + ', '.join('%.3ff' % x for x in v) + '}'
    GR = []
    for n in ns:
        c = Car(True); c.nm = n; c.skala = k = SK if n in HEAVY else 1.0; MODELS[n](c); cab = c.cab; d = DOORS[n]; W = DIM[n][0]; b, up, xw, zd = c.kab
        if k != 1: c.P = [p * k for p in c.P]; c.maska, c.klapa = (tuple(k * v for v in t) for t in (c.maska, c.klapa))
        wneka(c, cab) if k == 1 else None; GR.append(((cab.x1 + WNEKA - 0.005) * k, getattr(c, 'wneka_', 0.27) * k)); wlew(c, n); y = cab.belt - 0.045; x = d[0] / k + 0.035
        T['HINGE'].append('{%s, %s, %s}' % (f(*d), f(*c.maska), f(*c.klapa))); T['FILLER'].append('{%.3ff, %.3ff, %.3ff, %.2ff}' % c.wlew)
        T['CAB'].append(f(b * k, bio(n, c) * k, c.kier[0] * k, c.kier[1] * k, zd * k))
        T['DESK'].append(f(c.desk[0] * k, c.desk[1] * k, k)); l = KP.lustro(cab, c.kab, bio(n, c)); T['LUSTRO'].append(f(*(v * k for v in l[:5]), *l[5:])); zx = cab.x1 - 0.013; zy = cab.belt; T['KOKPIT'].append(f(*(v * k for v in (np.interp(zy - 0.06, [zy - 0.105, zy - 0.040, zy - 0.012], [zx - 0.0600, zx - 0.0660, zx - 0.0600]) - 0.0004, zy)), k))
        T['DOORP'].append(f(*(v * k for v in (x, y, cab.z(y) + 0.012, d[0] / k + 0.105, cab.belt - 0.100, cab.z(cab.belt - 0.1) - 0.030, cab.belt)), cab.sh * k if cab.wind and cab.sh - cab.belt > 0.1 else 9, 0.246 * k, 0.1545 * k, W + 0.006 * k, (cab.x1 - 0.075) * k))
    h = ['/* Plik tworzy tools/props/auta.py (python3 -I auta.py dane): nie poprawiać ręcznie. */', '#ifndef AUTA_DANE_H', '#define AUTA_DANE_H', '#define CARMESH_LIST ' + ', '.join('"%s"' % n for n in ns)]
    for k, v in T.items(): h.append('#define %s_DATA { \\\n  %s}' % (k, ', \\\n  '.join(v)))
    q = lambda n: KZ[WN.D_OF.get(n, n)]; lista = lambda v, m, z: '{' + ', '.join(['{%d, %s}' % (a[0], ', '.join('%.4ff' % x for x in a[1:])) for a in v] + ['{%d}' % z] * (m - len(v))) + '}'; kol = lambda t: '{0xFF%06X, %s}' % t
    mz, me = max(len(q(n)[0]) for n in ns), max(len(q(n)[1]) for n in ns)
    h += ['/* wnęka na stopy: gdzie się kończy (x) i jej zewnętrzna ścianka (|z|) */', '#define GRODZ_DATA {%s}' % ', '.join(f(*v) for v in GR)]
    h += ['/* wystrój kabin z tools/props/wnetrza.py: rodzaj, x, y, z, promień i pochylenie zegara; numer, x, y, z, pół szerokości i obrót napisu */', '#define KZEG_N %d' % mz, '#define KNAP_N %d' % me, '#define DMESH_DATA {%s}' % ', '.join('"D_%s"' % WN.D_OF.get(n, n) for n in ns),
          '#define ZEGARY_DATA { \\\n  %s}' % ', \\\n  '.join(lista(q(n)[0], mz, -1) for n in ns), '#define NAPISY_DATA { \\\n  %s}' % ', \\\n  '.join(lista(q(n)[1], me, -1) for n in ns),
          '#define KIEROWNICE ' + ', '.join('"KIER_%s"' % k for k in KIERY), '#define WYSTROJ_DATA { \\\n  %s}' % ', \\\n  '.join('{%d, %d, 0xFF%06X}' % (WN.W[n]['tarcze'], KIERY.index(WN.W[n]['kier'][0]), WN.W[n]['kier'][1]) for n in ns),
          '#define OBICIA_DATA { \\\n  %s}' % ', \\\n  '.join('{"%s", %s, %s, %s, %d}' % (n, kol(WN.W[n]['skora']), kol(WN.W[n]['sukno']), kol(WN.W[n]['drewno']), WN.W[n]['deska'] == DRE and n != 'KOMBI') for n in ns)]
    open(out, 'w').write('\n'.join(h + ['#endif', '']))


KAB = -0.03


def preview(ms, out):
    """szybki podgląd: rzut z buforem głębi, słońce + niebo"""
    from PIL import Image
    COL = {LAK: (0.10, 0.02, 0.025), BLO: (0.012, 0.012, 0.014), CHR: (0.55, 0.57, 0.6), SZY: (0.02, 0.03, 0.04), GUM: (0.02, 0.02, 0.02), CIE: (0.01, 0.01, 0.01), WNE: (0.12, 0.05, 0.02), REF: (0.8, 0.75, 0.6), TYL: (0.4, 0.01, 0.01), DRE: (0.25, 0.13, 0.05), BIA: (0.6, 0.58, 0.5), DAC: (0.02, 0.02, 0.022), KLO: (0.9, 0.7, 0.3), CZE: (0.6, 0.02, 0.02), TAP: (0.28, 0.23, 0.17), ZEG: (0.75, 0.72, 0.6)}
    import trimesh
    w, h = 760, 430; sheet = Image.new('RGB', (w * 2, h * -(-len(ms) // 1)))
    for r, (nm, P, N, F, S, A) in enumerate(ms):
        PT, S = S // 16, S % 16; F = F[(S[F[:, 0]] != SZY) & ~np.isin(PT[F[:, 0]], [int(v) for v in os.environ.get('BEZ', '').split(',') if v])]; P = P.copy(); V, T, NN, SS, AA = [P], [F], [N], [S], [A]; n = len(P)
        if nm.split('_')[0] in DIM:
            W, wr, wf, wrx = DIM[nm.split('_')[0]]; _, p2, n2, f2, s2, a2 = make('KOLO2' if nm[:3] in ('VAN', 'PIC', 'TRU', 'COA', 'TAN', 'BOX') else 'KOLO', True)
            for x in (wf, wrx):
                for z in (W - 0.04, 0.04 - W): V.append(p2 * [wr / 0.17, wr / 0.17, 1] + [x, wr, z]); T.append(f2 + n); NN.append(n2); SS.append(s2); AA.append(a2); n += len(p2)
        V.append(np.array([[-4, 0, -4], [-4, 0, 4], [4, 0, 4], [4, 0, -4]], float)); T.append(np.array([[0, 1, 2], [0, 2, 3]]) + n); NN.append(np.tile([0, 1.0, 0], (4, 1))); SS.append(np.full(4, 99)); AA.append(np.ones(4)); V, T, NN, SS, AA = (np.concatenate(v) for v in (V, T, NN, SS, AA)); m = trimesh.Trimesh(V, T, process=False)
        for v, eye in enumerate((tuple(float(q) for q in os.environ.get('OKO', '-1.1,1.25,-1.6').split(',')), (KAB, 0.655, -0.13))):
            eye = np.array(eye); f = -eye + [0, 0.35, 0] if v == 0 else np.array([1, -0.28, 0.13]); f /= np.linalg.norm(f); rt = np.cross(f, [0, 1, 0]); rt /= np.linalg.norm(rt); up = np.cross(rt, f); x, y = np.meshgrid((np.arange(w) + 0.5) / w * 2 - 1, 1 - (np.arange(h) + 0.5) / h * 2); k = 0.42 if v == 0 else 0.95; d = f + rt * (x[..., None] * k) + up * (y[..., None] * k * h / w); d = d.reshape(-1, 3); d /= np.linalg.norm(d, axis=1, keepdims=True)
            sky = lambda q: np.where(q[:, 1:2] > 0.02, np.array([0.42, 0.50, 0.62]) + 0.45 * np.exp(-np.abs(q[:, 1:2]) * 4), np.array([0.10, 0.095, 0.09])); img = sky(d); l, ri, ti = m.ray.intersects_location(np.tile(eye, (len(d), 1)), d, multiple_hits=False); tr = T[ti]; a, b, c_ = V[tr[:, 0]], V[tr[:, 1]], V[tr[:, 2]]; bc = trimesh.triangles.points_to_barycentric(np.stack([a, b, c_], 1), l)
            nn = (NN[tr] * bc[..., None]).sum(1); nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9); o = (AA[tr] * bc).sum(1)[:, None]; s = SS[tr[:, 0]]; al = np.array([COL.get(int(q), (0.12, 0.12, 0.12)) for q in s]); sun = np.array([0.45, 0.75, 0.5]); sun = sun / np.linalg.norm(sun); sh = ~m.ray.intersects_any(l + nn * 0.003, np.tile(sun, (len(l), 1))); V_ = -d[ri]; back = (nn * V_).sum(1) < -0.05
            E = (0.5 + 0.5 * nn[:, 1:2]) * o * 0.9 + (np.clip((nn * sun).sum(1), 0, 1) * sh)[:, None] * 2.2; R = 2 * (nn * V_).sum(1, keepdims=True) * nn - V_; fr = 0.04 + 0.96 * (1 - np.clip((nn * V_).sum(1), 0, 1))[:, None] ** 5; metal = (s == CHR)[:, None]; gl = np.isin(s, [LAK, BLO, CHR, SZY, KLO, REF])[:, None]; kr = np.where(metal, 0.75, fr * gl); col = al * E * ~metal + sky(R) * kr * (0.3 + 0.7 * o); col[back] = (1, 0, 1); img[ri] = col
            sheet.paste(Image.fromarray((np.clip(img / (img + 0.55) * 1.35, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8).reshape(h, w, 3)), (v * w, r * h))
    sheet.save(out, quality=90)


if __name__ == '__main__':
    from multiprocessing import Pool
    DANE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'auta_dane.h')
    if 'dane' in sys.argv: dane(DANE); sys.exit()
    if 'podglad' in sys.argv:
        k = sys.argv.index('podglad'); ns = sys.argv[k + 2:]; ms = [make(n.removesuffix('_L'), not n.endswith('_L')) for n in ns]
        for m in ms: print(m[0], len(m[3]), 'tr', len(m[1]), 'w', np.round(m[1].min(0), 3), np.round(m[1].max(0), 3))
        preview(ms, sys.argv[k + 1]); sys.exit()
    dane(DANE)
    with Pool(4) as p: ms = p.map(job, [(n, q) for n in MODELS for q in ((True,) if n[:2] == 'D_' else (True, False))], 1)
    b = [struct.pack('<4sI', b'AUT1', sum(len(m[3]) for m in ms))]
    for nm, P, N, F, S, A in ms:
        assert len(P) < 65536; b += [nm.encode().ljust(16, b'\0'), struct.pack('<IIII', 0, 0, len(P), F.size), np.round(P * 8192).astype('<i2').tobytes(), np.round(N * 127).astype('i1').tobytes(), np.round(np.clip(A, 0, 1) * 255).astype('u1').tobytes(), S.astype('u1').tobytes(), F.astype('<u2').tobytes()]; print(nm, len(F), 'tr', len(P), 'w')
    b = b''.join(b); open(OUT, 'wb').write(struct.pack('<I', len(b)) + zlib.compress(b, 9)); print('auta.bin', os.path.getsize(OUT) // 1024, 'KB')
