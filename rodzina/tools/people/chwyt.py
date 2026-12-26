"""Chwyty: dłoń ze stawami dopasowana do prawdziwej bryły przedmiotu (broń, magazynek, nabój, bęben, pistolet dystrybutora).
Zgięcia palców liczy najmniejszymi kwadratami: opuszki mają dotykać powierzchni, skóra nie może w nią wchodzić, stawy trzymają się naturalnych zakresów.
python3 chwyt.py KATALOG_ROBOCZY [NAZWA...] -> ../../src/chwyty.h (pozy dla silnika: kx_pose), podgląd w katalogu roboczym
Układ: milimetry w osiach broni (x w prawo, y w górę, z do tyłu; lufa ku -z), prawa dłoń; lewą liczy się w odbiciu lustrzanym."""
import os
import sys

os.environ.setdefault('OMP_NUM_THREADS', '1'); os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'props')]
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import distance_transform_edt, gaussian_filter
from scipy.optimize import least_squares
from scipy.spatial import cKDTree

import body as B
from body import Body
from people import BODY

WORK = sys.argv[1] if len(sys.argv) > 1 else '.'
MM = 1900.0
norm = lambda v: v / np.linalg.norm(v)
rad = np.radians


def rotv(v):
    a = np.linalg.norm(v)
    if a < 1e-9:
        return np.eye(3)
    x, y, z = v / a; K = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]]); return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def quat(R):
    w = np.sqrt(max(0, 1 + R[0, 0] + R[1, 1] + R[2, 2])) / 2
    if w > 1e-4:
        return np.array([(R[2, 1] - R[1, 2]) / (4 * w), (R[0, 2] - R[2, 0]) / (4 * w), (R[1, 0] - R[0, 1]) / (4 * w), w])
    i = int(np.argmax(np.diag(R))); j, k = (i + 1) % 3, (i + 2) % 3; s = np.sqrt(max(1e-12, 1 + R[i, i] - R[j, j] - R[k, k])) * 2; q = np.zeros(4)
    q[i] = s / 4; q[j] = (R[j, i] + R[i, j]) / s; q[k] = (R[k, i] + R[i, k]) / s; q[3] = (R[k, j] - R[j, k]) / s; return q


def halfrot(R):
    q = quat(R); q = norm(q + [0, 0, 0, 1]); x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


# ---------------------------------------------------------------- dłoń
PALM, FORE = 0, 1
# zakres ruchu stawów człowieka [stopnie, 0 = palec prosty]: kciuk (nasada: zgięcie, odwiedzenie, obrót; MCP; IP), palce (odwiedzenie; nasada; środkowy; końcowy)
ROM = [(-25, 45), (-35, 40), (-35, 40), (-8, 55), (-12, 78)] + [(-14, 14), (-22, 90), (0, 108), (-6, 78)] * 4
bone = lambda f, k: 2 + (f - 1) * 3 + (k - 1)  # palec 1..5, paliczek 1..3
NB = 17                                       # kości; za nimi NB-1 połówek stawów (17 + kość - 1)


class Hand:
    """prawa dłoń w układzie chwytu: środek pięści w zerze, palce ku -z, kciuk ku +y, wnętrze ku -x"""

    def __init__(self, build='m1'):
        import dlonie
        import skora
        g, ids, F = dlonie.hand(build); j1 = g.jt; gc = (j1['finger2-1.R'] + j1['finger4-1.R'] + j1['finger2-3.R'] + j1['finger4-3.R']) / 4
        r = Body(**BODY[build], grip=0.0); to = lambda P: np.stack([-(P - gc)[..., 0], (P - gc)[..., 2], (P - gc)[..., 1]], -1) * MM
        self.g0 = r; self.ids, self.F, self.gc = ids, F, gc; self.P = to(r.P[ids]); self.N = dlonie.vnormals(self.P, F); jt = {k: to(v) for k, v in r.jt.items() if k.endswith(('.R', '.R>'))}
        self.piv = np.zeros((NB, 3)); self.tail = np.zeros((NB, 3)); self.par = np.zeros(NB, int); self.piv[FORE] = jt['wrist.R']; self.elb = jt['lowerarm01.R']; self.par[PALM] = -1
        for f in range(1, 6):
            for k in range(1, 4):
                b = bone(f, k); self.piv[b] = jt[f'finger{f}-{k}.R']; self.tail[b] = jt[f'finger{f}-{k}.R>']; self.par[b] = b - 1 if k > 1 else PALM
        W, K2 = jt['wrist.R'], {f: jt[f'finger{f}-1.R'] for f in range(1, 6)}
        self.ax = norm(K2[3] - W); ac = K2[2] - K2[5]; self.ac = ac = norm(ac - self.ax * (ac @ self.ax)); self.pn = np.cross(ac, self.ax); self.pn *= np.sign(self.pn @ [-1, 0, 0])  # ku wnętrzu dłoni
        # osie zginania: obrót o kąt dodatni zgina ku wnętrzu dłoni
        self.fa, self.pad = np.zeros((NB, 3)), np.zeros((NB, 3))
        for f in range(1, 6):
            D = [norm(self.tail[bone(f, k)] - self.piv[bone(f, k)]) for k in (1, 2, 3)]; s = norm(sum(np.cross(u, v) for u, v in zip([self.ax] + D[:2], D)))  # palec w spoczynku jest już zgięty: jego własna płaszczyzna
            for k in range(1, 4):
                b = bone(f, k); d = D[k - 1]
                if f == 1:
                    p = -norm(np.cross(d, np.cross(-self.pn * 0.62 + ac * 0.55, d))); p = norm(p - d * (p @ d)); self.fa[b] = norm(np.cross(d, p))
                else:
                    self.fa[b] = norm(s - d * (s @ d)); p = np.cross(self.fa[b], d)
                self.pad[b] = p
        # wagi: wszystkie kości ciała -> 17 kości dłoni
        sk, bones, idx, w, sub = B.rig(); w = w[ids]; G = np.zeros((len(ids), NB))
        for n, i in idx.items():
            if n.startswith('finger') and n.endswith('.R'):
                G[:, bone(int(n[6]), int(n[8]))] += w[:, i]
            elif n.startswith('lowerarm'):
                G[:, FORE] += w[:, i]
            else:
                G[:, PALM] += w[:, i]
        self.G = G / G.sum(1, keepdims=True); self.B4, self.W4 = skora.hand_weights(self)
        # prawdziwe zgięcie stawów w spoczynku (dłoń rozluźniona nie jest prosta), a z niego zakres ruchu parametrów
        rest = np.zeros((6, 4)); an = lambda u, v, x: np.arctan2(np.cross(u, v) @ x, u @ v)
        for f in range(1, 6):
            D = [norm(self.tail[bone(f, k)] - self.piv[bone(f, k)]) for k in (1, 2, 3)]; rest[f, 1] = an(norm(self.piv[bone(f, 1)] - W), D[0], self.fa[bone(f, 1)]) - rad(8) if f > 1 else 0
            for k in (2, 3):
                rest[f, k] = an(D[k - 2], D[k - 1], self.fa[bone(f, k)])
        self.rest = rest; self.LO, self.HI = np.array(ROM, float).T * np.pi / 180; self.rest21 = np.zeros(21)
        for f in range(1, 6):
            for k in (1, 2, 3):
                i = (0, 3, 4)[k - 1] if f == 1 else 5 + (f - 2) * 4 + k; self.rest21[i] = rest[f, k]; self.LO[i] -= rest[f, k]; self.HI[i] -= rest[f, k]
        # połówki stawów: skóra przy zgięciu układa się na łuku, a nie zapada
        o = np.argsort(-self.G, 1)[:, :3]; a, b, c = np.take_along_axis(self.G, o, 1).T; a, b = a - c * 0.999, b - c; t = b / np.maximum(a + b, 1e-9)
        self.b1, self.b2, self.w2 = o[:, 0].copy(), o[:, 1].copy(), t.copy()
        for v in range(len(ids)):
            p, q = self.b1[v], self.b2[v]
            if self.par[q] == p:
                h, base = NB + q - 1, p
            elif self.par[p] == q:
                h, base = NB + p - 1, p
            else:
                continue
            self.b2[v] = h; self.w2[v] = min(1.0, 2 * t[v])  # t <= 0,5: zawsze między kością główną a połówką
        # grupy skóry: opuszki, wnętrze dłoni, widełki między kciukiem a palcem
        best = np.full(len(ids), 1e9); self.near = np.zeros(len(ids), int)
        for b in range(2, NB):
            d = self.tail[b] - self.piv[b]; s = np.clip((self.P - self.piv[b]) @ d / (d @ d), 0, 1); e = np.linalg.norm(self.P - self.piv[b] - s[:, None] * d, axis=1); w = e < best; best[w] = e[w]; self.near[w] = b
        self.near[self.G[:, PALM] + self.G[:, FORE] > 0.6] = 0
        self.grp = {}
        for b in range(2, NB):
            d = self.tail[b] - self.piv[b]; s = (self.P - self.piv[b]) @ d / (d @ d); m = (self.near == b) & (self.N @ self.pad[b] > 0.55) & (s > 0.15); m &= s < (0.95 if (b - 2) % 3 == 2 else 0.9); self.grp[(b - 2) // 3 + 1, (b - 2) % 3 + 1] = np.flatnonzero(m)
        pm = (self.near == 0) & (self.N @ self.pn > 0.6) & (self.G[:, FORE] < 0.05); self.grp['palm'] = np.flatnonzero(pm)
        web = (K2[2] * 0.45 + self.piv[bone(1, 2)] * 0.55); self.grp['web'] = np.argsort(np.linalg.norm(self.P - web, axis=1))[:6]
        heel = W + self.ax * 22 - ac * 16; m = np.flatnonzero(pm); self.grp['heel'] = m[np.argsort(np.linalg.norm(self.P[m] - heel, axis=1))[:14]]
        self.pen = np.flatnonzero(self.G[:, FORE] < 0.3); self.few = np.union1d(self.pen[::2], np.concatenate(list(self.grp.values())))
        self.size = np.linalg.norm(K2[3] - W) / 109.4  # wielkość dłoni względem bohatera
        # grubość wnętrza dłoni tuż za nasadą palców: tyle od kości do pręta, który się o nie oparł
        X = self.P[(self.G[:, FORE] < 0.05) & (self.near == 0) & (self.N @ self.pn > 0.2)] - ((self.piv[bone(3, 1)] + self.piv[bone(4, 1)]) / 2 - self.ax * 16); u, v = X @ self.ax, X @ self.pn; lo, hi = 0.0, 60.0
        for _ in range(18):
            h = (lo + hi) / 2; lo, hi = (h, hi) if np.hypot(u, v - h).min() < 11.2 else (lo, h)
        self.palm = hi - 12.0
        self.rb = np.array([0.0, 0.0] + [r for r in (9.6, 7.6, 7.9, 7.4, 6.4) for _ in range(3)])

    # parametry: kciuk (3 obroty nasady, MCP, IP), palce 2..5 (odwiedzenie, MCP, PIP, DIP)
    def joints(self, q):
        R = [np.eye(3)] * NB; b = bone(1, 1); d = norm(self.tail[b] - self.piv[b])
        R[b] = rotv(self.pad[b] * q[1] + d * q[2]) @ rotv(self.fa[b] * q[0]); R[bone(1, 2)] = rotv(self.fa[bone(1, 2)] * q[3]); R[bone(1, 3)] = rotv(self.fa[bone(1, 3)] * q[4])
        for f in range(2, 6):
            a = q[5 + (f - 2) * 4:]; b = bone(f, 1); R[b] = rotv(self.pn * a[0]) @ rotv(self.fa[b] * a[1]); R[b + 1] = rotv(self.fa[b + 1] * a[2]); R[b + 2] = rotv(self.fa[b + 2] * a[3])
        return R

    def mats(self, R0, t0, J, fore=None):
        """macierze 3x4 kości i połówek stawów"""
        M = np.zeros((2 * NB - 1, 3, 4)); M[PALM, :, :3] = R0; M[PALM, :, 3] = t0
        for b in range(1, NB):
            P = M[self.par[b] if b != FORE else PALM]; Rj = J[b] if b != FORE else (np.eye(3) if fore is None else fore); p = self.piv[b]; w = P[:, :3] @ p + P[:, 3]
            for i, r in ((b, Rj), (NB + b - 1, halfrot(Rj))):
                M[i, :, :3] = P[:, :3] @ r; M[i, :, 3] = w - M[i, :, :3] @ p
        return M

    def skin(self, M, ids=None):
        i = slice(None) if ids is None else ids; A = (M[self.B4[i]] * self.W4[i][:, :, None, None]).sum(1); return np.einsum('nij,nj->ni', A[:, :, :3], self.P[i]) + A[:, :, 3]


# ---------------------------------------------------------------- bryła przedmiotu: odległość ze znakiem na siatce
class Solid:
    def __init__(self, parts, lo, hi, h=0.8, extra=None):
        """parts: bryły manifold (osie broni); lo, hi: pudełko w mm; extra: funkcja odległości drugiej dłoni"""
        self.lo, self.h, self.extra = np.array(lo, float), h, extra; n = np.ceil((np.array(hi, float) - lo) / h).astype(int) + 1; self.n = n; occ = np.zeros(n, bool)
        for m in parts:
            q = m.transform(np.array([[0, 0, 1.0, 0], [0, 1.0, 0, 0], [-1.0, 0, 0, 0]])); bb = m.bounding_box()  # tnie w poprzek (x)
            for i in range(n[0]):
                x = lo[0] + i * h
                if x < bb[0] - h or x > bb[3] + h:
                    continue
                pg = q.slice(-x).to_polygons()
                if not pg:
                    continue
                im = Image.new('1', (n[2], n[1])); d = ImageDraw.Draw(im); ar = [p[:, 0] @ np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) @ p[:, 1] for p in pg]
                for s in (0, 1):
                    for p, a in zip(pg, ar):
                        if (a > 0) == (s == 1):  # najpierw obrysy, potem dziury
                            continue
                        d.polygon([((z - lo[2]) / h, (y - lo[1]) / h) for z, y in p], fill=1 - s)
                occ[i] |= np.asarray(im)[: n[1], : n[2]]
        self.occ = occ; self.g = gaussian_filter((distance_transform_edt(~occ) - distance_transform_edt(occ)) * h, 0.6)

    def __call__(self, P):
        q = (P - self.lo) / self.h; c = np.clip(q, 0, self.n - 1.001); i = c.astype(int); f = c - i; g = self.g; x, y, z = i.T; u, v, w = f.T; s = 0
        for a, wa in ((0, 1 - u), (1, u)):
            for b, wb in ((0, 1 - v), (1, v)):
                for k, wc in ((0, 1 - w), (1, w)):
                    s = s + g[x + a, y + b, z + k] * wa * wb * wc
        s = s + np.linalg.norm(q - c, axis=1) * self.h
        return s if self.extra is None else np.minimum(s, self.extra(P))


def handsolid(P, F):
    """odległość od powierzchni drugiej dłoni"""
    import trimesh
    m = trimesh.Trimesh(P, F, process=False); s, i = trimesh.sample.sample_surface(m, 16000, seed=1); n = m.face_normals[i]; t = cKDTree(s)

    def f(Q):
        d, k = t.query(Q, k=3); return ((Q[:, None] - s[k]) * n[k]).sum(-1).mean(1) * 0.7 + np.sign(((Q - s[k[:, 0]]) * n[k[:, 0]]).sum(1)) * d[:, 0] * 0.3
    return f


def segdist(a0, a1, b0, b1):
    """najmniejsza odległość odcinków, po wierszach"""
    dot = lambda p, q: (p * q).sum(-1)
    u, v, w = a1 - a0, b1 - b0, a0 - b0; a, b, c, d, e = dot(u, u), dot(u, v), dot(v, v), dot(u, w), dot(v, w); D = a * c - b * b; s = np.clip((b * e - c * d) / np.maximum(D, 1e-9), 0, 1)
    t = np.clip((b * s + e) / c, 0, 1); s = np.clip((b * t - d) / a, 0, 1); return np.linalg.norm(w + s[..., None] * u - t[..., None] * v, axis=-1)


# pary paliczków, które nie mogą się przeniknąć (sąsiednie palce; kciuk z trzema palcami)
PAIR = [(bone(f, k), bone(f + 1, m), 0.8) for f in range(2, 5) for k in (2, 3) for m in (2, 3)] + [(bone(1, k), bone(f, m), 1.6) for k in (2, 3) for f in (2, 3, 4) for m in (1, 2, 3)]
PA, PB, PS = np.array([p[0] for p in PAIR]), np.array([p[1] for p in PAIR]), np.array([p[2] for p in PAIR])




def basis(f, n):
    """obrót dłoni: kierunek przedramienia (z) i wnętrza dłoni (-x)"""
    z = norm(np.array(f, float)); x = -np.array(n, float); x = norm(x - z * (x @ z)); return np.stack([x, np.cross(z, x), z], 1)


def obejmij(H, sdf, R, fwd=16.0, thumb=(5, -30, -12, 8, 12), lift=55.0):
    """dłoń zamyka się na pręcie idącym przez zero wzdłuż y tak jak prawdziwa: wnętrze dłoni opiera się o pręt (fwd mm za nasadą palców),
    potem każdy palec zgina się staw po stawie, a staw staje, gdy skóra jego paliczka dotknie. Zwraca t, q"""
    own = {b: np.flatnonzero((H.near == b) & (H.G[:, FORE] < 0.1)) for b in range(2, NB)}; pm = np.flatnonzero((H.G[:, FORE] < 0.05) & (((H.near == 0) & (H.N @ H.pn > 0.2)) | (H.near == 2) | (H.near == 3)))
    q = np.clip(rad(np.array(list(thumb) + [0, 0, 4, 2] * 4, float)) - H.rest21, H.LO, H.HI); base = (H.piv[bone(3, 1)] + H.piv[bone(4, 1)]) / 2 - H.ax * fwd; lo, hi = 0.0, lift
    for _ in range(18):
        h = (lo + hi) / 2; t = -(R @ (base + H.pn * h)); lo, hi = (h, hi) if sdf(H.skin(H.mats(R, t, H.joints(q)), pm)).min() < -0.8 else (lo, h)
    for f in range(2, 6):
        i = 6 + (f - 2) * 4; deep = lambda x, k: sdf(H.skin(H.mats(R, t, H.joints(x)), own[bone(f, k)])).min()
        while deep(q, 1) < -0.4 and q[i] - rad(2) > H.LO[i]:
            q[i] -= rad(2)
        for st in (rad(3), rad(0.6)):
            fr = 0
            while fr < 3:
                x = q.copy(); w = np.array([1, 1.15, 0.7]); w[:fr] = 0; x[i:i + 3] = np.minimum(x[i:i + 3] + w * st, H.HI[i:i + 3])
                if np.allclose(x, q):
                    break
                hit = [k for k in (1, 2, 3) if deep(x, k) < -0.35]
                if hit:
                    fr = max(fr + 1, max(hit)); continue
                q = x
    return t, q


def fit(H, sdf, g, verbose=1):
    """g: p, f, n (ustawienie), q (kąty w stopniach), touch {grupa: waga}, aim [(grupa, punkt, waga)], loose (mm, stopnie swobody ustawienia)"""
    R0, t0 = basis(g['f'], g['n']), np.array(g['p'], float); LO, HI = H.LO, H.HI
    if g.get('wrap'):  # start z dłoni zamkniętej na pręcie
        t, q = obejmij(H, sdf, R0, **g['wrap']); g = dict(g, q=np.degrees(q), n0=1); t0 = t
    q0 = np.clip(rad(np.array(g['q'], float)), LO + 1e-3, HI - 1e-3)
    sp, sr = g.get('loose', (7, 9)); soft = g.get('soft', 0.8); ids = H.pen; sa = rad(g.get('stiff', 16))
    grp = {k: H.grp[k] for k in g['touch']}; tips = [(bone(f, k)) for f in range(1, 6) for k in (2, 3)]
    wj = np.ones(21)

    few, full_ = H.few, len(H.P); fw = np.flatnonzero(H.G[H.few, FORE] < 0.3); fo = np.isin(H.near[few[fw]], [bone(f, 3) for f in range(1, 6)]); al = soft + 0.5 * fo

    pw = [1.25, 0.0]

    def res(x, full=False):
        R, t, q = rotv(x[:3]) @ R0, t0 + x[3:6] * 10, x[6:]; J = H.joints(q); M = H.mats(R, t, J); r = []; V = np.zeros((full_, 3)); s = np.zeros(full_); i = slice(None) if full else few; V[i] = H.skin(M, i); s[i] = sdf(V[i])
        dp = np.maximum(0, -s[few[fw]] - al); r.append(dp * pw[0] + np.maximum(0, dp - 0.6) * pw[1])
        for k, w in g['touch'].items():
            e = s[grp[k]]; m = e.min(); so = m - 1.2 * np.log(np.exp(-(e - m) / 1.2).mean()); r.append([w * (6 + 0.35 * (so - 6) if so > 6 else max(so, -3)) * 0.5])
        for k, p, w in g.get('aim', ()):
            r.append(w * (V[H.grp[k]].mean(0) - np.array(p, float)) * 0.35)
        r.append((q - q0) / sa * 0.8 * wj); r.append(x[:3] / rad(sr) * 1.2); r.append(x[3:6] * 10 / sp * 1.2)
        d = q[5:].reshape(4, 4); r.append((d[:, 3] - 0.62 * d[:, 2]) / rad(9)); r.append((d[1:, 1] - d[:-1, 1])[1:] / rad(16)); r.append((d[1:, 2] - d[:-1, 2])[1:] / rad(18)); r.append((d[:, 0] - d[:, 0].mean()) / rad(12))
        # palce nie przenikają się nawzajem
        A = np.einsum('bij,bj->bi', M[:NB, :, :3], H.piv) + M[:NB, :, 3]; Z = np.einsum('bij,bj->bi', M[:NB, :, :3], H.tail) + M[:NB, :, 3]
        r.append(np.maximum(0, H.rb[PA] + H.rb[PB] - PS - segdist(A[PA], Z[PA], A[PB], Z[PB])) * 0.6)
        if full:
            return R, t, q, J, V, s, {k: s[grp[k]].min() for k in grp}
        return np.concatenate([np.atleast_1d(a) for a in r])
    lo, hi = np.concatenate([[-0.9] * 3, [-4.5] * 3, LO]), np.concatenate([[0.9] * 3, [4.5] * 3, HI]); best = None
    xs = np.concatenate([[0.1] * 3, [0.4] * 3, [0.25] * 21]); rng = np.random.default_rng(5); aimed = {k[0] for k, _, _ in g.get('aim', ()) if not isinstance(k, str)}; run = []
    for k in range(g.get('n0', 14)):  # palce zamykają się na przedmiocie z zewnątrz, z różnych ustawień
        q1 = q0.copy(); op = (0.15, 0.5, 0.9)[k % 3]
        for f in range(1, 6):
            if f not in aimed and not g.get('wrap'):
                q1[slice(3, 5) if f == 1 else slice(6 + (f - 2) * 4, 9 + (f - 2) * 4)] *= op
        v = min(1, k / 3); x = np.concatenate([rng.normal(0, sr * 0.7, 3) * rad(1) * v, (rng.normal(0, sp * 0.7, 3) * v - norm(np.array(g['n'], float)) * (7, 0)[k % 2] * (not g.get('wrap'))) / 10, np.clip(q1, LO + 1e-3, HI - 1e-3)])
        s = least_squares(res, np.clip(x, lo + 1e-3, hi - 1e-3), bounds=(lo, hi), method='trf', max_nfev=16, diff_step=2e-4, x_scale=xs); run.append((s.cost, k, s.x))
    run.sort(key=lambda a: a[0])
    for _, k, x in run[:2]:
        s = least_squares(res, x, bounds=(lo, hi), method='trf', max_nfev=50, diff_step=2e-4, x_scale=xs)
        if best is None or s.cost < best.cost:
            best = s
    pw[:] = (2.0, 5.0); best = least_squares(res, best.x, bounds=(lo, hi), method='trf', max_nfev=40, diff_step=2e-4, x_scale=xs)  # na koniec twarda powierzchnia: skóra jej nie przebija
    R, t, q, J, V, s, tc = res(best.x, True)
    if verbose:
        dg = np.degrees(q); print('%-9s koszt %6.1f  najgłębiej %.1f mm (%d wierz. > 1,5)  przesunięcie %s mm, obrót %.0f°\n   kciuk %s\n   palce %s\n   styk %s' % (g['name'], best.cost, -s[H.pen].min(), (s[H.pen] < -1.5).sum(), np.round(best.x[3:6] * 10, 1), np.degrees(np.linalg.norm(best.x[:3])), np.round(dg[:5]).astype(int),
              ' | '.join(str(np.round(dg[5 + i * 4:9 + i * 4]).astype(int)) for i in range(4)), ' '.join('%s:%.1f' % (k if isinstance(k, str) else '%d%d' % k, v) for k, v in tc.items())))
    return dict(R=R, t=t, q=q, J=J, V=V, s=s)


# ---------------------------------------------------------------- przedmioty i chwyty
F0 = [0, 0, 0, 10, 15]
MX = np.array([-1.0, 1, 1])
SHELL = (0, -72, -128)  # nabój tuż pod oknem ładowania strzelby


def wieniec(fi=0):
    """chwyt wieńca kierownicy: x od osi koła na zewnątrz, y wzdłuż wieńca (w stronę kciuka), z ku kierowcy; te same pozy służą obu rękom.
    Dłoń leży na wieńcu od zewnątrz, cztery palce obejmują go od tyłu, a kciuk jest z drugiej strony, od kierowcy. Silnik przetacza ten chwyt wokół rury (kxh_rim), żeby nadgarstek był prosto"""
    c, s = np.cos(rad(fi)), np.sin(rad(fi)); R = np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])

    def nad(y, st, r):  # punkt nad rurą: y wzdłuż wieńca, kąt od strony kierowcy, odstęp od osi rury; wieniec jest zakrzywiony
        a = rad(st); return (-y * y / (2 * 0.088 * MM) - np.sin(a) * r, y, np.cos(a) * r)
    G = {(f, k): 1 for f in (2, 3, 4, 5) for k in (1, 2, 3)}; G.update({(1, 3): 1.4, 'palm': 1.6}); a, b = rad(25), rad(9); fo = (-np.sin(a) * np.cos(b), -np.sin(b), np.cos(a) * np.cos(b))
    return dict(name='KOLO' + ('_M%d' % -fi if fi < 0 else '_P%d' % fi if fi else ''), gun='kolo', left=0, p=(0, 0, 0), f=tuple(R @ fo), n=tuple(R @ (-np.cos(a), 0, -np.sin(a))), wrap=dict(fwd=16.0), touch=G, aim=[((1, 3), nad(44, fi + 38, 12), 1.2)], loose=(4, 6), stiff=11)


def grips():
    """left: układ odbity w x (liczy się jak prawą dłoń); obj: części przedmiotu; near: druga dłoń, której też nie wolno przeniknąć"""
    P = [0, 55, 75, 42]
    return [
        dict(name='COLT_R', gun='colt', left=0, p=(13, -48, -22), f=(0.22, -0.30, 0.93), n=(-0.96, 0, 0.22), q=[5, 8, 0, 6, 6, 0, 14, 48, 26] + P * 3, touch={(3, 2): 1, (3, 3): 1, (4, 2): 1, (4, 3): 1, (5, 2): 0.8, (5, 3): 1, (1, 3): 1, 'palm': 1},
             aim=[((2, 3), (0, -36, -80), 1.6), ('web', (2, -26, 11), 1.0)]),
        dict(name='COLT_L', gun='colt', left=1, near='COLT_R', p=(28, -62, -58), f=(0.45, -0.34, 0.83), n=(-0.86, 0.02, 0.46), q=[0, 0, 0, 5, 5] + [0, 45, 55, 28] * 4, touch={(2, 3): 1, (3, 3): 1, (4, 3): 1, (5, 3): 0.7, (1, 3): 1, 'palm': 1}, loose=(10, 12)),
        dict(name='COLT_M', gun='colt', only='COLT_M', left=1, p=(6, -118, -22), f=(0.50, -0.80, 0.33), n=(-0.62, -0.10, 0.78), q=[10, 10, 0, 15, 15] + [0, 30, 30, 15] + [0, 40, 45, 25] + [0, 55, 70, 40] + [0, 60, 75, 42], touch={(2, 3): 1, (3, 3): 1, (1, 3): 1},
             aim=[((2, 3), (-3, -78, -50), 0.7), ((1, 3), (9, -88, -20), 0.7), ((3, 3), (-9, -88, -30), 0.7)], loose=(26, 32)),
        dict(name='COLT_Z', gun='colt', left=1, p=(2, 0, -14), f=(0.93, 0.05, 0.36), n=(0, -1, 0), q=[10, 0, 0, 10, 10] + [0, 45, 55, 30] * 4, touch={(2, 3): 1, (3, 3): 1, (4, 3): 1, 'palm': 0.6, 'heel': 0.4}, loose=(16, 18)),
        dict(name='COLT_P', gun='colt', left=1, near='COLT_R', p=(3, -98, -20), f=(0.34, -0.34, 0.88), n=(-0.20, 0.94, 0.28), q=[10, 15, 0, 15, 20] + [0, 25, 30, 18] * 4, touch={'palm': 2.5, 'heel': 1, (2, 3): 0.3, (3, 3): 0.3}, loose=(12, 14)),
        dict(name='WIN_R', gun='win', left=0, p=(12, -31, 24), f=(0.25, 0.30, 0.92), n=(-0.93, 0.25, 0.2), q=[5, 5, 0, 15, 20, 0, 14, 42, 24, 0, 48, 62, 36, 0, 50, 66, 38, 0, 52, 68, 40], touch={(3, 2): 0.7, (3, 3): 1, (4, 2): 0.7, (4, 3): 1, (5, 3): 1, (1, 3): 1, (1, 2): 0.6, 'palm': 1},
             aim=[((2, 3), (0, -54, -54), 0.8), ('web', (3, -4, 32), 0.4)], loose=(6, 8), n0=12),
        dict(name='WIN_L', gun='win', left=1, p=(-2, -48, -394), f=(0.70, -0.24, 0.68), n=(-0.17, 0.97, 0.18), q=[0, 5, 0, 10, 15] + [0, 40, 50, 30] * 4, touch={(2, 3): 1, (3, 3): 1, (4, 3): 1, (5, 3): 1, (1, 3): 1, 'palm': 2.5}, aim=[('web', (20, -34, -414), 0.4)], loose=(8, 10), n0=14),
        dict(name='WIN_N', gun='win', shell=1, left=1, p=(26, -92, -110), f=(0.70, -0.55, 0.46), n=(-0.55, 0.80, 0.22), q=[15, 10, 0, 20, 20] + [0, 45, 45, 22] + [0, 50, 55, 28] + [0, 62, 75, 42] + [0, 66, 78, 44], touch={(2, 3): 1, (3, 3): 1, (1, 3): 1},
             aim=[((2, 3), (-11, -76, -134), 0.7), ((3, 3), (-11, -77, -116), 0.6), ((1, 3), (11, -76, -122), 0.8)], loose=(26, 32)),
        dict(name='TOM_R', gun='tommy', left=0, p=(12, -84, -28), f=(0.22, -0.16, 0.95), n=(-0.96, 0, 0.22), q=[5, 10, 0, 10, 10, 0, 22, 50, 26] + P * 3, touch={(3, 2): 1, (3, 3): 1, (4, 2): 1, (4, 3): 1, (5, 2): 0.8, (5, 3): 1, (1, 3): 1, 'palm': 1},
             aim=[((2, 3), (0, -43, -96), 1.6), ('web', (2, -56, -14), 0.8)], loose=(9, 12)),
        dict(name='TOM_L', gun='tommy', left=1, p=(15, -66, -357), f=(0.42, -0.34, 0.84), n=(-0.88, 0, 0.44), q=[0, 10, 0, 15, 15] + P * 4, touch={(2, 2): 1, (2, 3): 1, (3, 2): 1, (3, 3): 1, (4, 2): 1, (4, 3): 1, (5, 2): 0.8, (5, 3): 1, (1, 3): 1, 'palm': 1}, loose=(10, 14)),
        dict(name='TOM_D', gun='tommy', left=1, p=(60, -110, -188), f=(0.40, -0.40, 0.82), n=(-0.90, 0.25, 0.35), q=[5, 20, 0, 10, 10] + [0, 45, 45, 25] * 4, touch={(2, 3): 1, (3, 3): 1, (4, 3): 1, (5, 3): 0.8, (1, 3): 1, 'palm': 1}, loose=(22, 26)),
        dict(name='TOM_B', gun='tommy', left=1, p=(8, 30, -186), f=(0.78, 0.10, 0.60), n=(-0.35, -0.90, -0.25), q=[10, 10, 0, 15, 15] + [0, 50, 65, 35] * 4, touch={(2, 2): 0.6, (2, 3): 1, (1, 3): 1}, aim=[((2, 3), (-2, 30, -207), 0.8), ((1, 3), (3, 28, -184), 0.5)], loose=(12, 11)),
        dict(name='NAL_R', gun='nalewak', left=0, p=(20, 2, 4), f=(0.28, 0.52, 0.80), n=(-0.93, -0.30, 0.10), q=[5, 10, 0, 15, 20] + [0, 50, 62, 36] + [0, 55, 66, 38] + [0, 58, 68, 40] + [0, 60, 70, 42], touch={(2, 3): 1, (3, 3): 1, (4, 3): 1, (5, 3): 0.8, (1, 3): 0.8, 'palm': 2.0},
             aim=[((2, 3), (-4, -36, -40), 1.0), ((3, 3), (-4, -39, -24), 0.7), ((4, 3), (-4, -39, -5), 0.7), ((5, 3), (-3, -38, 13), 0.6), ('web', (4, 16, -28), 0.4)], loose=(16, 22), n0=16),
    ] + [wieniec(0)]


def kolo():
    """wieniec kierownicy z auta (promień 0,088, grubość 0,0062 jednostki), punkt chwytu w zerze"""
    import manifold3d as m3
    r = m3.CrossSection.circle(0.0062 * MM, 24).translate((0.088 * MM, 0)).revolve(120).translate((-0.088 * MM, 0, 0)); return dict(parts=[('KOLO', 0, r)])


def freeposes():
    """dłonie bez przedmiotu: rozluźniona i pięść"""
    return dict(LUZ=[6, -8, 0, 10, 14] + [2, 10, 16, 10, 0, 14, 20, 12, 0, 18, 22, 12, -2, 20, 24, 12], PIESC=[20, -35, -35, 34, 46] + [0, 49, 70, 42, 0, 47, 70, 42, 0, 45, 66, 40, 0, 41, 60, 38])


def solid_of(g, bron, cache={}):
    k = (g['gun'], g.get('only'), g.get('shell'))
    if k not in cache:
        c = kolo() if g['gun'] == 'kolo' else getattr(bron, g['gun'])(); ms = [m for n, _, m in c['parts'] if not g.get('only') or n == g['only']]
        if g.get('shell'):
            ms.append(bron.cyl(-31, 31, 10.2, n=20).translate(np.array(SHELL, float) + [0, 0, 0]))
        cache[k] = ms
    p = np.array(g['p'], float) * (MX if g['left'] else 1); return Solid(cache[k], p - [110, 105, 125], p + [110, 105, 105], 0.9)


def run(g):
    import bron
    H = Hand(); S = solid_of(g, bron); m = MX if g['left'] else np.ones(3); near = None
    if g.get('near'):
        o = next(x for x in grips() if x['name'] == g['near']); r = fit(H, (lambda s: lambda P: s(P))(solid_of(o, bron)), o, 0); near = handsolid(r['V'], H.F)
    sdf = (lambda P: S(P * m)) if near is None else (lambda P: np.minimum(S(P * m), near(P * m)))
    r = fit(H, sdf, g); r['name'] = g['name']; return r


FIST = {'colt': (27, -64), 'win': (-36, -30), 'tommy': (43, -86), 'nalewak': (5, -8), 'kolo': (0, 0)}  # środek układu modeli w bron.bin (a, b)
K = 1.75 / 1900


def export(res, path):
    """pozy w układzie modelu broni, skala widoku z oczu; lewa dłoń w odbiciu x"""
    H = Hand(); G = {g['name']: g for g in grips()}; I = np.eye(3); rows = []; fmt = lambda a: ', '.join('%.5gf' % v if '.' in '%.5g' % v or 'e' in '%.5g' % v else '%.5g' % v for v in a)
    for n, g in G.items():
        r = res[n]; a, b = FIST[g['gun']]; t = (np.array(r['t']) - np.array([0, b, -a])) * K; rows.append((n, r['R'], t, H.joints(r['q']), r['q']))
    for n, q in freeposes().items():
        q = np.clip(rad(np.array(q, float)), H.LO, H.HI); rows.append((n, I, np.zeros(3), H.joints(q), q))
    stub = H.piv[FORE]; ax = norm(H.elb - stub)  # siatka dłoni kończy się na nadgarstku, dalej idzie rękaw
    o = ['/* wygenerowane przez tools/people/chwyt.py: chwyty dopasowane do brył broni; nie zmieniać ręcznie */', 'enum { ' + ', '.join('HP_' + r[0] for r in rows) + ', HP_COUNT };', '#define HAND_NB %d' % NB,
         'static const int8_t HAND_PAR[HAND_NB] = {%s};' % ', '.join(str(max(p, 0) if i else -1) for i, p in enumerate(H.par)), 'static const float HAND_PIV[HAND_NB][3] = {%s};' % ', '.join('{%s}' % fmt(p * K) for p in H.piv),
         'static const float HAND_WRIST_AXIS[3] = {%s}, HAND_STUB[3] = {%s};' % (fmt(ax), fmt(stub * K)), 'static const float HAND_TAIL[HAND_NB][3] = {%s};' % ', '.join('{%s}' % fmt(p * K) for p in H.tail), 'static const float HAND_FLEX[HAND_NB][3] = {%s};' % ', '.join('{%s}' % fmt(p) for p in H.fa),
         'static const float HAND_AX[3] = {%s}, HAND_AC[3] = {%s}, HAND_PN[3] = {%s}, HAND_PAD[3] = {%s};' % tuple(fmt(v) for v in (H.ax, H.ac, H.pn, H.pad[2])), 'static const float HAND_REST[21] = {%s}, HAND_RAD[HAND_NB] = {%s};' % (fmt(H.rest21), fmt(H.rb * K)), '#define HAND_PALM %.5gf' % (H.palm * K),
         '/* te same chwyty jako prawdziwe kąty 21 stawów [rad] (kx_skel.h): dla dłoni każdej wielkości */', 'static const float HAND_ANG[HP_COUNT][21] = {', *['  [HP_%s] = {%s},' % (r[0], fmt(r[4] + H.rest21)) for r in rows], '};',
         '/* ustawienie dłoni (kwaternion, przesunięcie) i obroty stawów: przedramię, kciuk 1-3, palce 2-5 po trzy */', 'static const KxHandPose HAND_POSE[HP_COUNT] = {']
    for n, R, t, J, _ in rows:
        o.append('  [HP_%s] = {{%s}, {%s}, {{0, 0, 0, 1}, {0, 0, 0, 1}, %s}},' % (n, fmt(quat(R)), fmt(t), ', '.join('{%s}' % fmt(quat(J[b])) for b in range(2, NB))))
    open(path, 'w').write('\n'.join(o + ['};', '']))


if __name__ == '__main__':
    import pickle
    from multiprocessing import Pool
    want = sys.argv[2:]; c = os.path.join(WORK, 'chwyty.pkl'); res = pickle.load(open(c, 'rb')) if os.path.exists(c) else {}; G = [g for g in grips() if not want or g['name'] in want]
    with Pool(4) as p:
        for r in p.imap_unordered(run, G, 1):
            res[r['name']] = {k: r[k] for k in ('R', 't', 'q', 'V')}
    pickle.dump(res, open(c, 'wb')); export(res, os.path.join(HERE, '..', '..', 'src', 'chwyty.h')); print('chwyty.h', len(res), 'chwytów')
