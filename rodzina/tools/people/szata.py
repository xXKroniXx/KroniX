"""Ubrania wyrastające z ciała: skóra tułowia, rąk i nóg staje się napiętą tkaniną, dostaje naddatek i opada w symulacji
(engine/tools/cloth). Rękaw i tułów to jeden kawałek, więc bark układa się jak w prawdziwej koszuli, a wagi kości są takie jak skóry."""
import os
import sys

import numpy as np
import trimesh
from scipy.sparse import coo_matrix

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../engine/tools/cloth'))
from kx_cloth import Sdf, drape  # noqa: E402
import body  # noqa: E402
from body import (ARM_L, ARM_R, CHEST, FOOT_L, FOOT_R, FORE_L, FORE_R, HAND_L, HAND_R, HEAD, JAW, LEG_L, LEG_R, LID,
                  NECK, PELVIS, SHIN_L, SHIN_R, SKIRT_L, SKIRT_R)

TAU = 2 * np.pi


def gauss(x, s):
    return np.exp(-(np.asarray(x) / s) ** 2)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def vnormals(P, F):
    n = np.zeros_like(P)
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    for k in range(3):
        np.add.at(n, F[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def split(T, n):
    """podział trójkątów na cztery; zwraca nowe trójkąty i pary rodziców nowych punktów"""
    E = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1)
    e, inv = np.unique(E, axis=0, return_inverse=True)
    a, b, c = (inv.reshape(-1) + n).reshape(3, -1)
    return np.concatenate([np.c_[T[:, 0], a, c], np.c_[T[:, 1], b, a], np.c_[T[:, 2], c, b], np.c_[a, b, c]]), e


def edge(T):
    """krawędzie brzegu, skierowane jak w trójkącie"""
    E = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
    _, i, c = np.unique(np.sort(E, 1), axis=0, return_index=True, return_counts=True)
    return E[i[c == 1]]


def cloth_body(t):
    """ciało pod ubranie: bez drobnych nierówności, których tkanina nie pokazuje"""
    if not hasattr(t, 'Ps'):
        T = np.r_[t.Fb[:, :3], t.Fb[:, [0, 2, 3]]]
        n = len(t.P)
        i, j = np.r_[T[:, 0], T[:, 1], T[:, 2]], np.r_[T[:, 1], T[:, 2], T[:, 0]]
        A = coo_matrix((np.ones(2 * len(i)), (np.r_[i, j], np.r_[j, i])), (n, n)).tocsr(); A.data[:] = 1
        d = np.maximum(np.asarray(A.sum(1)).ravel(), 1)[:, None]
        k = (t.G[:, [HAND_L, HAND_R, HEAD, JAW, LID, FOOT_L, FOOT_R]].sum(1) < 0.3)[:, None]
        P = t.P.copy()
        for _ in range(14):
            for l in (0.55, -0.50):
                P += ((A @ P) / d - P) * l * k
        if getattr(t.b, 'build', 'm1')[0] != 'f':  # mięsień naramienny nie odznacza się spod wełny: rękaw spada z ramienia prosto
            for s, (a, f) in enumerate(((ARM_L, FORE_L), (ARM_R, FORE_R))):
                A = t.b.piv[a]; u = t.b.piv[f] - A; l = np.linalg.norm(u); u /= l
                d = (P - A) @ u
                v = P - A - d[:, None] * u
                w = smooth(0.25, 0.85, t.arm[s]) * smooth(-0.030, 0.010, d) * smooth(0.120, 0.060, d)
                P = P - v * (0.17 * w)[:, None]
        P = body.chest_cap(P, t.ysh, t.k)  # tkanina opiera się na bryle, nie na drobnych kształtach
        t.Ps = P
    return t.Ps


def rowna_piers(t, T, P, G):
    """siatka ciała zagęszcza się na szczycie piersi dziesięć razy: szyta z niej tkanina marszczyła się tam w szpic. Kółko dostaje oczka takie jak reszta klatki"""
    from scipy.interpolate import griddata
    from scipy.spatial import Delaunay, cKDTree
    k = t.k
    for s in (1, -1):
        L = np.linalg.norm(P[T] - P[np.roll(T, -1, 1)], axis=2)
        c, n = np.bincount(T.ravel(), L.ravel(), len(P)), np.bincount(T.ravel(), minlength=len(P))
        x, y = P[:, 0] * s, P[:, 1]
        m = (x > 0.020 * k) & (x < 0.080 * k) & (y < t.ysh - 0.030 * k) & (y > t.ysh - 0.160 * k) & (P[:, 2] > 0.02 * k) & (n > 2)
        g = np.flatnonzero(m)[np.argsort(c[m] / n[m])[:28]]
        if len(g) < 28 or np.median(c[g] / n[g]) > 0.0030:
            continue
        o = P[g].mean(0)
        u = (np.linalg.norm(P - o, axis=1) < 0.0140 * k) & m
        zla = u[T].any(1)
        nx = {b: a for a, b in edge(T[zla]).tolist()}  # brzeg dziury, przeciwnie do wyjętych trójkątów
        a = next(iter(nx)); L_ = []
        while a not in L_:
            L_.append(a); a = nx[a]
        if len(L_) != len(nx):
            continue
        q = P[L_]
        R = np.linalg.norm(q - o, axis=1).mean(); nr = max(6, len(L_) // 2)
        th = np.arange(nr) / nr * TAU
        W = np.r_[o[None, :2], o[:2] + 0.52 * R * np.c_[np.cos(th), np.sin(th)]]
        z = griddata(P[u | np.isin(np.arange(len(P)), L_)][:, :2], P[u | np.isin(np.arange(len(P)), L_)][:, 2], W)
        zle = ~np.isfinite(z)  # poza obrysem punktów: jak najbliższy sąsiad
        if zle.any():
            o_ = np.flatnonzero(u | np.isin(np.arange(len(P)), L_)); z[zle] = P[o_[cKDTree(P[o_][:, :2]).query(W[zle])[1]], 2]
        d, i = cKDTree(P).query(np.c_[W, z], k=6)
        w = 1 / (d + 1e-4); w /= w.sum(1, keepdims=True)
        A = np.r_[q[:, :2], W]
        D = Delaunay(A).simplices
        C = A[D].mean(1); e0, e1 = q[:, :2], np.roll(q[:, :2], -1, 0)
        ins = np.zeros(len(C), bool)
        for a_, b_ in zip(e0, e1):
            h = (a_[1] > C[:, 1]) != (b_[1] > C[:, 1])
            with np.errstate(divide='ignore', invalid='ignore'):
                ins ^= h & (C[:, 0] < (b_[0] - a_[0]) * (C[:, 1] - a_[1]) / (b_[1] - a_[1]) + a_[0])
        D = D[ins]
        v = A[D]; f = (v[:, 1, 0] - v[:, 0, 0]) * (v[:, 2, 1] - v[:, 0, 1]) - (v[:, 1, 1] - v[:, 0, 1]) * (v[:, 2, 0] - v[:, 0, 0]) < 0
        D[f] = D[f][:, ::-1]  # przodem do patrzącego (+z)
        nr_ = np.r_[np.array(L_), len(P) + np.arange(len(W))]
        P, G = np.r_[P, np.c_[W, z]], np.r_[G, (G[i] * w[..., None]).sum(1)]
        T = np.r_[T[~zla], nr_[D]]
    i, T = np.unique(T, return_inverse=True)
    return T.reshape(-1, 3), P[i], G[i]


def body_sdf(t, mask, key, h=0.0035):
    """pole odległości części ciała (maska wierzchołków), zapamiętane przy krawcu"""
    c = t.__dict__.setdefault('_sdf', {})
    if key not in c:
        T = np.r_[t.Fb[:, :3], t.Fb[:, [0, 2, 3]]]
        N = vnormals(cloth_body(t), T)
        f = T[mask[T].all(1)]
        m = trimesh.Trimesh(cloth_body(t), f, process=False)
        q, i = trimesh.sample.sample_surface(m, 60000, seed=1)
        n = (N[f[i]] * trimesh.triangles.points_to_barycentric(m.triangles[i], q)[..., None]).sum(1)
        c[key] = Sdf(q, n / np.linalg.norm(n, axis=1, keepdims=True), h)
    return c[key]


class Szata:
    """jedna warstwa ubrania. mask: wierzchołki ciała (13380), sub: ile razy zagęścić siatkę"""

    def __init__(self, t, mask, sub=1):
        self.extra = ()
        self.t = t
        f = t.Fb[mask[t.Fb].all(1)]
        T = np.r_[f[:, :3], f[:, [0, 2, 3]]]
        i, T = np.unique(T, return_inverse=True)
        T = T.reshape(-1, 3)
        T, P, G = rowna_piers(t, T, cloth_body(t)[i], t.G[i])
        for _ in range(sub):
            n = len(P)
            T, e = split(T, n)
            P, G = np.r_[P, P[e].mean(1)], np.r_[G, G[e].mean(1)]
        self.P, self.T, self.G = P, T, G
        self._arm()

    # ---- opis punktów
    def _arm(self):
        """udział ręki i nogi, oś kończyny, położenie wzdłuż niej"""
        t, P, G = self.t, self.P, self.G
        p = t.b.piv
        self.arm = np.stack([G[:, [ARM_L, FORE_L, HAND_L]].sum(1), G[:, [ARM_R, FORE_R, HAND_R]].sum(1)], 1)
        self.leg = np.stack([G[:, [LEG_L, SHIN_L, FOOT_L]].sum(1), G[:, [LEG_R, SHIN_R, FOOT_R]].sum(1)], 1)
        self.axis = np.tile([0, -1.0, 0], (len(P), 1))
        self.along = np.zeros(len(P))  # długość od barku [jedn.]
        self.c = P * [0, 1, 0]         # punkt na osi kończyny albo tułowia
        for s, (a, f, h) in enumerate(((ARM_L, FORE_L, HAND_L), (ARM_R, FORE_R, HAND_R))):
            m = self.arm[:, s] > 0.02
            A = np.array([p[a], p[f], p[h]])
            l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(A, axis=0), axis=1))]
            u = [(A[1] - A[0]) / l[1], (A[2] - A[1]) / (l[2] - l[1])]
            q = P[m]
            d0, d1 = (q - A[0]) @ u[0], (q - A[1]) @ u[1]
            k = smooth(-0.03, 0.03, (q - A[1]) @ (u[0] + u[1]) / 2)
            ax = u[0] * (1 - k[:, None]) + u[1] * k[:, None]
            w = smooth(0.1, 0.9, self.arm[m, s])[:, None]
            self.axis[m] = self.axis[m] * (1 - w) + ax * w
            self.along[m] = d0 * (1 - k) + (l[1] + d1) * k
            self.c[m] = (A[0] + d0[:, None] * u[0]) * (1 - k[:, None]) + (A[1] + d1[:, None] * u[1]) * k[:, None]
        self.arml = l
        self.axis /= np.linalg.norm(self.axis, axis=1, keepdims=True)

    @property
    def N(self):
        return vnormals(self.P, self.T)

    def lap(self):
        T, n = self.T, len(self.P)
        i = np.r_[T[:, 0], T[:, 1], T[:, 1], T[:, 2], T[:, 2], T[:, 0]]
        j = np.r_[T[:, 1], T[:, 0], T[:, 2], T[:, 1], T[:, 0], T[:, 2]]
        A = coo_matrix((np.ones(len(i)), (i, j)), (n, n)).tocsr()
        A.data[:] = 1
        d = np.asarray(A.sum(1)).ravel()
        return A, d

    def border(self):
        return edge(self.T)

    def refine(self, m):
        """zagęszcza trójkąty, w których leży choć jeden punkt z m (przed cięciem wąskich kształtów)"""
        k = m[self.T].any(1)
        n = len(self.P)
        S, e = split(self.T[k], n)
        for a in ('P', 'G', 'axis', 'along', 'c', 'arm', 'leg', *self.extra):
            v = getattr(self, a)
            setattr(self, a, np.concatenate([v, v[e].mean(1)]))
        # trójkąty obok zagęszczonych: dzielone tak, żeby na styku nie było dziury
        key = {tuple(x): n + i for i, x in enumerate(e.tolist())}
        out = [S]
        for t in self.T[~k].tolist():
            md = [key.get((min(a, b), max(a, b))) for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0]))]
            q = []
            for v, x in zip(t, md):
                q.append(v)
                if x is not None:
                    q.append(x)
            if len(q) == 3:
                out.append([q])
            else:  # wachlarz od środka pierwszej podzielonej krawędzi
                s = next(i for i, x in enumerate(q) if x >= n)
                q = q[s:] + q[:s]
                out.append([[q[0], q[i], q[i + 1]] for i in range(1, len(q) - 1)])
        self.T = np.concatenate([np.asarray(o).reshape(-1, 3) for o in out]).astype(int)
        return self

    # ---- krój
    def taut(self, sdf, ease, it=60, free=None):
        """napięta tkanina: wygładza się jak błona, ale nie wchodzi bliżej ciała niż ease"""
        A, d = self.lap()
        b = np.zeros(len(self.P), bool); b[self.border().ravel()] = True
        lam = np.where(b, 0.0, 0.6) if free is None else 0.6 * free * ~b
        ease = np.broadcast_to(np.asarray(ease, float), (len(self.P),))
        for k in range(it):
            self.P = self.P + ((A @ self.P) / d[:, None] - self.P) * lam[:, None]
            if k % 3 == 2 or k == it - 1:
                self.P = sdf.wrap(self.P, ease, it=2, inside=True)
        return self

    def hull(self, ease, w, harm=9, drop=None, dol=None):
        """tułów: materiał idzie prosto nad wklęsłościami (talia, mostek, plecy), jak skrojony: obrys przekroju + ease(y);
        drop: poniżej tej wysokości materiał spada prosto z najszerszego miejsca (nie podwija się pod pośladki)"""
        t = self.t
        ys = np.linspace(self.P[:, 1].max(), t.ycrotch, 60)
        H, C = t.support(t.trunk_mask, ys, sy=1.6, harm=harm)
        H = H + np.array([ease(y) for y in ys])[:, None]
        R, _, _ = t.ring(H, C, ys, 144)
        Cx = np.stack([C[:, 0], C[:, 1]], 1)
        if drop is not None:
            Cx = np.where((ys < drop)[:, None], Cx[np.argmin(np.abs(ys - drop))], Cx)
        a = np.arctan2(R[:, :-1, 0] - Cx[:, :1], R[:, :-1, 2] - Cx[:, 1:])
        r = np.hypot(R[:, :-1, 0] - Cx[:, :1], R[:, :-1, 2] - Cx[:, 1:])
        g = np.linspace(-np.pi, np.pi, 181)
        M = np.stack([np.interp(g, *(lambda o: (a[i][o], r[i][o]))(np.argsort(a[i])), period=TAU) for i in range(len(ys))])
        if drop is not None:
            i = int(np.argmin(np.abs(ys - drop)))
            M[i:] = np.maximum.accumulate(M[i:], axis=0)
        elif not t.fem:
            M = self._pion(ys, g, M, t.ytal if dol is None else dol)
        self._hull = ys, Cx, g, M
        self.P = self._push(self.P, w)
        return self

    def _pion(self, ys, g, M, dol):
        """męski krój: z klatki piersiowej materiał spada prosto do wysokości dol (talia albo biodra), a nie wraca pod piersią (linia od punktu do punktu, nad wklęsłościami)"""
        t = self.t
        r = np.flatnonzero((ys < t.ysh - 0.020 * t.k) & (ys > dol))
        w = 0.40 + 0.60 * smooth(1.75, 0.95, np.abs(g))  # z przodu całkiem, po bokach zostaje trochę wcięcia
        y = ys[r]
        for j in range(M.shape[1]):
            v = M[r, j]; h = []
            for i in range(len(r)):  # górna otoczka wypukła profilu
                while len(h) > 1 and (v[h[-1]] - v[h[-2]]) * (y[i] - y[h[-2]]) >= (v[i] - v[h[-2]]) * (y[h[-1]] - y[h[-2]]):
                    h.pop()
                h.append(i)
            e = np.interp(-y, -y[h], v[h])
            M[r, j] = v + np.maximum(e - v, 0) * w[j]
        return M

    def rho(self, th, y):
        ys, C, g, M = self._hull
        j = np.clip((ys[0] - y) / (ys[0] - ys[1]), 0, len(ys) - 1.001); i = j.astype(int); w = j - i
        u = (th + np.pi) / TAU * 180; k = np.clip(u.astype(int), 0, 179); e = u - k
        f = lambda i: M[i, k] * (1 - e) + M[i, k + 1] * e
        return f(i) * (1 - w) + f(i + 1) * w

    def mid(self, y):
        ys, C, _, _ = self._hull
        return np.interp(y, ys[::-1], C[::-1, 0]), np.interp(y, ys[::-1], C[::-1, 1])

    def _push(self, P, w):
        cx, cz = self.mid(P[:, 1])
        x, z = P[:, 0] - cx, P[:, 2] - cz
        r = np.maximum(np.hypot(x, z), 1e-6)
        k = 1 + np.maximum(self.rho(np.arctan2(x, z), P[:, 1]) - r, 0) * w / r
        return np.c_[cx + x * k, P[:, 1], cz + z * k]

    def widen(self, R, m):
        """kończyna: promień od osi co najmniej R na punkt"""
        v = self.P - self.c
        v -= self.axis * (v * self.axis).sum(1, keepdims=True)
        r = np.maximum(np.linalg.norm(v, axis=1), 1e-6)
        self.P = self.P + v / r[:, None] * (np.maximum(R - r, 0) * m)[:, None]
        return self

    def cut(self, f, keep_loop=False):
        """zostaje strona f > 0 (wartości na punktach); brzeg idzie dokładnie po linii f = 0"""
        T = self.T
        f = np.where(np.abs(f) < 1e-7, 1e-7, f)
        s = f[T] > 0
        k = s.sum(1)
        out = [T[k == 3]]
        new, base = [], len(self.P)
        key = {}

        def mid(a, b):
            q = (a, b) if a < b else (b, a)
            if q not in key:
                key[q] = base + len(new)
                x = f[a] / (f[a] - f[b])
                new.append((a, b, x))
            return key[q]
        for t_, s_ in zip(T[(k == 1) | (k == 2)].tolist(), s[(k == 1) | (k == 2)].tolist()):
            if sum(s_) == 1:
                i = s_.index(True); a, b, c = t_[i], t_[i - 2], t_[i - 1]
                out.append([[a, mid(a, b), mid(a, c)]])
            else:
                i = s_.index(False); a, b, c = t_[i], t_[i - 2], t_[i - 1]
                p, q = mid(a, b), mid(a, c)
                out.append([[p, b, c], [p, c, q]])
        self.T = np.concatenate([np.asarray(o).reshape(-1, 3) for o in out]).astype(int)
        if new:
            a, b, x = (np.array(v) for v in zip(*new))
            a, b = a.astype(int), b.astype(int)
            for n in ('P', 'G', 'axis', 'along', 'c', 'arm', 'leg', *self.extra):
                v = getattr(self, n)
                xx = x.reshape(-1, *([1] * (v.ndim - 1)))
                setattr(self, n, np.concatenate([v, v[a] * (1 - xx) + v[b] * xx]))
        self.pack()
        return self

    def pack(self):
        i, T = np.unique(self.T, return_inverse=True)
        self.T = T.reshape(-1, 3)
        for n in ('P', 'G', 'axis', 'along', 'c', 'arm', 'leg', *self.extra):
            setattr(self, n, getattr(self, n)[i])

    def island(self):
        """zostaje tylko największy spójny kawałek (odcięte rękawy odpadają)"""
        from scipy.sparse.csgraph import connected_components
        T, n = self.T, len(self.P)
        g = coo_matrix((np.ones(2 * len(T)), (np.r_[T[:, 0], T[:, 0]], np.r_[T[:, 1], T[:, 2]])), (n, n))
        l = connected_components(g, False)[1][T[:, 0]]
        self.T = T[l == np.bincount(l).argmax()]
        self.pack()
        return self

    def loop(self, near):
        """zamknięty brzeg najbliżej wysokości near: numery punktów po kolei"""
        nx = {a: b for a, b in self.border().tolist()}
        best, seen = None, set()
        for s in list(nx):
            if s in seen:
                continue
            L, a = [], s
            while a not in seen and a in nx:
                seen.add(a); L.append(a); a = nx[a]
            q = np.abs(self.P[L, 1].mean() - near)
            if len(L) > 8 and (best is None or q < best[0]):
                best = (q, L)
        return np.array(best[1])

    def dense(self, loop, d):
        """brzeg bez długich odcinków: dłuższe niż d dostają punkty pośrednie. Zwraca nowy brzeg po kolei"""
        out, F, T, par = [], [], self.T, []
        n = len(self.P)
        key = {}
        for i, f in enumerate(T.tolist()):
            for j in range(3):
                key[f[j], f[(j + 1) % 3]] = i, f[(j + 2) % 3]
        rm = np.zeros(len(T), bool)
        for a, b in zip(loop.tolist(), np.roll(loop, -1).tolist()):
            out.append(a)
            m = int(np.linalg.norm(self.P[a] - self.P[b]) / d)
            if m < 1:
                continue
            i, c = key[a, b]
            if rm[i]:  # trójkąt już podzielony od innej krawędzi
                continue
            rm[i] = True
            q = [a, *range(n, n + m), b]; n += m
            par += [(a, b, x / (m + 1)) for x in range(1, m + 1)]
            out += q[1:-1]
            F += [[u, v, c] for u, v in zip(q, q[1:])]
        if par:
            a, b, x = (np.array(v) for v in zip(*par))
            for k in ('P', 'G', 'axis', 'along', 'c', 'arm', 'leg', *self.extra):
                v = getattr(self, k); xx = x.reshape(-1, *([1] * (v.ndim - 1)))
                setattr(self, k, np.concatenate([v, v[a] * (1 - xx) + v[b] * xx]))
            self.T = np.r_[T[~rm], np.array(F)]
        return np.array(out)

    def skirt(self, loop, ys, shape):
        """dół (poły, spódnica) doszyty do brzegu loop; shape(j, x, z): obrys wiersza j dla punktów brzegu"""
        n0, n, t = len(self.P), len(loop), self.t
        p0 = self.P[loop]
        Q = np.concatenate([(lambda q: np.c_[q[0], np.full(n, y), q[1]])(shape(j, p0[:, 0], p0[:, 2])) for j, y in enumerate(ys)])
        id_ = np.r_[loop[None], n0 + np.arange(len(ys) * n).reshape(len(ys), n)]
        a, b = id_[:-1], id_[1:]
        a1, b1 = np.roll(a, -1, 1), np.roll(b, -1, 1)
        F = np.r_[np.c_[a.ravel(), b1.ravel(), a1.ravel()], np.c_[a.ravel(), b.ravel(), b1.ravel()]]
        self.P, self.G = np.r_[self.P, Q], np.r_[self.G, np.zeros((len(Q), 24))]
        z = np.zeros((len(Q), 2))
        self.arm, self.leg = np.r_[self.arm, z], np.r_[self.leg, z]
        self.axis = np.r_[self.axis, np.tile([0, -1.0, 0], (len(Q), 1))]
        self.along = np.r_[self.along, np.zeros(len(Q))]
        self.c = np.r_[self.c, Q * [0, 1, 0]]
        fn = np.cross(self.P[F[:, 1]] - self.P[F[:, 0]], self.P[F[:, 2]] - self.P[F[:, 0]])
        if (fn * ((self.P[F].mean(1) - p0.mean(0)) * [1, 0, 1])).sum() < 0:
            F = F[:, ::-1]
        self.T = np.r_[self.T, F]
        # od bioder w dół materiał idzie za miednicą, a niżej za kośćmi pół; przejście bez skoku
        y = self.P[:, 1]
        S = np.zeros((len(y), 24))
        k = smooth(t.yhip + 0.035, t.yhip - 0.05, y); l = smooth(-0.035, 0.035, self.P[:, 0])
        S[:, SKIRT_L], S[:, SKIRT_R], S[:, PELVIS] = k * l, k * (1 - l), 1 - k
        kn = t.b.piv[SHIN_L]  # tył poniżej kolana leży na łydce: gdy noga się zgina, unosi materiał, zamiast przez niego przechodzić
        c = 0.82 * smooth(kn[1] + 0.030, kn[1] - 0.060, y) * smooth(0.040, -0.040, self.P[:, 2] - kn[2])
        l2 = smooth(-0.045, 0.045, self.P[:, 0])
        S[:, SHIN_L], S[:, SHIN_R] = c * k * l2, c * k * (1 - l2)
        S[:, SKIRT_L] *= 1 - c; S[:, SKIRT_R] *= 1 - c
        q = (smooth(t.yhip + 0.085, t.yhip + 0.035, y) * (self.arm.max(1) < 0.4))[:, None]
        self.G = self.G * (1 - q) + S * q
        return id_

    def okryj(self, P, F, y1, luz=0.0030):
        """poły leżą na spodniach (P, F), a nie w nich: poniżej y1 materiał odsuwa się na zewnątrz tyle, ile trzeba, łagodnie na boki"""
        m = trimesh.Trimesh(P, F, process=False)
        i = np.flatnonzero((self.P[:, 1] < y1) & (self.arm.max(1) < 0.4))
        cx, cz = self.mid(self.P[i, 1])
        D = np.c_[self.P[i, 0] - cx, np.zeros(len(i)), self.P[i, 2] - cz]
        D /= np.maximum(np.linalg.norm(D, axis=1, keepdims=True), 1e-9)
        loc, ray, _ = m.ray.intersects_location(self.P[i] + D * 0.12, -D, multiple_hits=False)
        q = np.zeros(len(self.P)); h = 0.12 - np.linalg.norm(loc - (self.P[i] + D * 0.12)[ray], axis=1)
        q[i[ray]] = np.where(h > -0.05, h + luz, 0)
        q = np.maximum(q, 0)
        A, d = self.lap()
        r = q.copy()
        for _ in range(30):
            r = np.maximum((A @ r) / np.ravel(d), q)
        w = np.zeros((len(self.P), 3)); w[i] = D
        self.P = self.P + w * (r * smooth(y1, y1 - 0.02, self.P[:, 1]))[:, None]
        return q.max()

    def sim(self, sdf, **kw):
        """układanie; tułów i poły nie widzą rąk, więc o nie nie zaczepiają"""
        t = self.t
        if self.arm.max() > 0.6:
            hd = t.G[:, [FORE_L, FORE_R, HAND_L, HAND_R]].sum(1)
            kw.update(sdf2=body_sdf(t, (t.arm[0] + t.arm[1] < 0.8) & (hd < 0.2) & (t.G[:, [HEAD, JAW, LID]].sum(1) < 0.99), 'tors'), sel=self.arm.max(1) < 0.45)
        self.P = drape(self.P, self.T, sdf, self.axis, **kw)
        A, d = self.lap()
        b = np.zeros(len(self.P), bool); b[self.border().ravel()] = True
        for l in (0.5, -0.45):  # drobny szum siatki znika, fałdy zostają
            self.P = self.P + ((A @ self.P) / d[:, None] - self.P) * (l * ~b)[:, None]
        self.even()
        return self

    def even(self, it=5):
        """równy brzeg: punkty brzegu wygładzają się tylko między sobą"""
        e = self.border()
        n = len(self.P)
        B = coo_matrix((np.ones(2 * len(e)), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]])), (n, n)).tocsr()
        d = np.asarray(B.sum(1)).ravel()
        k = (d > 0)[:, None]
        for _ in range(it):
            self.P = np.where(k, self.P + ((B @ self.P) / np.maximum(d, 1)[:, None] - self.P) * 0.5, self.P)
        return self

    def mark(self, legs=False):
        """zapamiętuje krój sprzed symulacji: wzór tkaniny biegnie potem razem z fałdami"""
        t, P, n = self.t, self.P, len(self.P)
        cu = np.zeros((n, 5, 2))
        if legs:
            for s in (0, 1):
                cu[:, 2 + s] = np.c_[np.arctan2(P[:, 0] * (1 - 2 * s) - self.hx, P[:, 2]) * 0.052 * (1 - 2 * s), P[:, 1]]
        else:
            a = self.arc(P)
            cu[:, 0] = cu[:, 1] = np.c_[a, P[:, 1]]
            h = np.interp(P[:, 1], self.ys[::-1], ((self.s[:, -1] - self.s[:, 0]) / 2)[::-1])  # plecy: osobny kawałek materiału, nitka prosta wzdłuż kręgosłupa, szew na boku
            cu[:, 4] = np.c_[np.where(a < 0, -1, 1) * (np.abs(a) - h), P[:, 1]]
            for s in (0, 1):
                v = P - self.c
                cu[:, 2 + s] = np.c_[np.arctan2(v[:, 2], v[:, 0] * (1 - 2 * s)) * 0.036, -self.along]  # 0 = na zewnątrz, szew od środka
        self.R0, self.cu, self.extra = P.copy(), cu, ('R0', 'cu')
        return self

    # ---- współrzędne krawieckie
    def chart(self, y0, y1, ny=90, nth=144):
        """powierzchnia tułowia jako mapa (kąt, wysokość): z niej biorą się naszywki i UV"""
        t = self.t
        f = self.T[self.arm[self.T].max(1).max(1) < 0.55]
        m = trimesh.Trimesh(self.P, f, process=False)
        ys = np.linspace(y1, y0, ny)
        b = self.P[self.arm.max(1) < 0.4]
        cz = np.array([(lambda q: (q[:, 2].min() + q[:, 2].max()) / 2 if len(q) else np.nan)(b[np.abs(b[:, 1] - y) < 0.012]) for y in ys])
        cz = np.interp(np.arange(ny), np.flatnonzero(~np.isnan(cz)), cz[~np.isnan(cz)])
        from scipy.ndimage import gaussian_filter1d
        cz = gaussian_filter1d(cz, 4)
        th = np.linspace(-np.pi, np.pi, nth + 1)
        O = np.stack([np.zeros((ny, nth + 1)), np.repeat(ys[:, None], nth + 1, 1), np.repeat(cz[:, None], nth + 1, 1)], 2)
        D = np.stack([np.sin(th), 0 * th, np.cos(th)], 1)[None].repeat(ny, 0)
        far = 0.5
        loc, ray, _ = m.ray.intersects_location((O + D * far).reshape(-1, 3), -D.reshape(-1, 3), multiple_hits=False)
        r = np.full(ny * (nth + 1), np.nan)
        r[ray] = np.linalg.norm(loc - O.reshape(-1, 3)[ray], axis=1)
        r = r.reshape(ny, nth + 1)
        r[r > 0.4] = np.nan
        for i in range(ny):
            ok = ~np.isnan(r[i])
            r[i] = np.interp(th, th[ok], r[i][ok], period=TAU) if ok.sum() > 6 else np.nan
        ok = ~np.isnan(r[:, 0])
        r = np.stack([np.interp(np.arange(ny), np.flatnonzero(ok), r[ok, j]) for j in range(nth + 1)], 1)
        P = O + D * r[..., None]
        s = np.cumsum(np.c_[np.zeros(ny), np.linalg.norm(np.diff(P, axis=1), axis=2)], 1)
        s -= s[:, [nth // 2]]
        self.th, self.ys, self.s, self.cz, self.Pc = th, ys, s, cz, P
        t.ty, t.tcz = ys[::-1], cz[::-1]
        self.source()
        from tailor import grid_normals
        N = grid_normals(P, True)
        if (N * D).sum() < 0:
            N = -N
        for k in range(3):
            N[..., k] = gaussian_filter1d(gaussian_filter1d(N[..., k], 1.0, axis=0), 1.0, axis=1, mode='wrap')

        def sf(a, y, off):
            a, y, off = (np.array(v, float) for v in np.broadcast_arrays(a, y, off))
            j = np.clip((ys[0] - y) / (ys[0] - ys[1]), 0, ny - 1.001); i0 = j.astype(int); w = j - i0
            out = np.empty(a.shape + (3,))
            for ix in np.ndindex(a.shape):
                q = []
                for i in (i0[ix], i0[ix] + 1):
                    u = np.interp((a[ix] - s[i, 0]) % (s[i, -1] - s[i, 0]) + s[i, 0], s[i], np.arange(nth + 1)); k = min(int(u), nth - 1); e = u - k
                    q.append(np.r_[P[i, k] * (1 - e) + P[i, k + 1] * e, N[i, k] * (1 - e) + N[i, k + 1] * e])
                q = q[0] * (1 - w[ix]) + q[1] * w[ix]
                out[ix] = q[:3] + q[3:] / max(np.linalg.norm(q[3:]), 1e-9) * off[ix]
            return out
        t._ly, t._ll = ys[::-1], ((s[:, -1] - s[:, 0]) / 2)[::-1]
        t._jy, t._jl = t._ly, t._ll
        self.sf = sf
        return sf

    def arc(self, P):
        """(a, y): długość łuku od środka przodu na wysokości y"""
        y = np.clip(P[:, 1], self.ys[-1], self.ys[0])
        j = np.clip((self.ys[0] - y) / (self.ys[0] - self.ys[1]), 0, len(self.ys) - 1.001); i = j.astype(int); w = j - i
        a = np.arctan2(P[:, 0], P[:, 2] - np.interp(y, self.ys[::-1], self.cz[::-1]))
        u = (a + np.pi) / TAU * (len(self.th) - 1); k = np.clip(u.astype(int), 0, len(self.th) - 2); e = u - k
        g = lambda i: self.s[i, k] * (1 - e) + self.s[i, k + 1] * e
        return g(i) * (1 - w) + g(i + 1) * w

    # ---- zapis
    def emit(self, slot, fab, lods, lip=0.0026, sh=1.0, seam=True, legs=False, memo=None):
        """dodaje warstwę do zbieracza: UV wzdłuż nitki, szew rękawa, grubość brzegu, trzy poziomy szczegółu; memo: ta sama siatka w drugim układzie dostaje te same trójkąty"""
        from heads import decimate
        t, P, T, R0, cu = self.t, self.P, self.T, self.R0, self.cu
        N = self.N
        n = len(P)
        lim = self.leg if legs else self.arm
        per = (0.052 if legs else 0.036) * TAU
        dark = np.ones(n)
        if seam and not legs:
            am = lim.max(1)
            E = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1)
            x = (am[E[:, 0]] > 0.5) != (am[E[:, 1]] > 0.5)
            e = E[x & (R0[E].mean(1)[:, 1] > t.ysh - 0.2)]
            dark[np.unique(e)] = 0.88
        FL = []
        b = None
        for L in lods:
            if not L:
                FL.append(None); continue
            F = memo[L] if memo and L in memo else decimate(P, T, L)
            if memo is not None:
                memo[L] = F
            if os.environ.get('GADAJ'):
                print('   ', slot, len(T), '->', len(F), 'cel', L)
            b = edge(F) if b is None else b
            m = R0[F].mean(1)
            if legs:
                isl = 2 + (m[:, 0] < 0).astype(int)
            else:
                k = lim[F].mean(1)
                isl = np.where(k.max(1) > 0.5, 2 + (k[:, 1] > k[:, 0]), np.where((np.abs(cu[F, 0, 0]) > np.abs(cu[F, 4, 0]) * 1.1).all(1), 4, m[:, 0] < 0)).astype(int)
            uv = cu[F, isl[:, None]]
            if not legs:  # tył: a = +-połowa obwodu po właściwej stronie
                bad = (isl < 2)[:, None] & (np.sign(uv[..., 0]) != (1 - 2 * isl)[:, None]) & (np.abs(uv[..., 0]) > 0.03)
                uv[..., 0] = np.where(bad, -uv[..., 0], uv[..., 0])
            lm = isl >= 2
            d = uv[..., 0] - uv[:, :1, 0]
            uv[..., 0] -= np.where(lm[:, None], np.round(d / per) * per, 0)
            FL.append((F, uv))
        keyF = [f for f in FL if f]
        V = np.concatenate([f.ravel() for f, _ in keyF]); U = np.concatenate([u.reshape(-1, 2) for _, u in keyF])
        kk = np.c_[V, np.round(U * 2048).astype(int)]
        _, first, inv = np.unique(kk, axis=0, return_index=True, return_inverse=True)
        inv = inv.reshape(-1)
        faces, o = [], 0
        for f in FL:
            if f is None:
                faces.append(None); continue
            faces.append(inv[o:o + f[0].size].reshape(-1, 3)); o += f[0].size
        v = V[first]
        W = self.four(v)
        s_ = np.broadcast_to(np.asarray(sh, float), (n,))[v] * dark[v]
        sl = slot if np.isscalar(slot) else slot[v]
        t.o.add(P[v], U[first], sl, fab, W, faces, s_, N[v])
        if lip and len(b):
            self._lip(b, N, slot, fab, lip, cu, lim, R0)
        return self

    def _lip(self, b, N, slot, fab, lip, cu, lim, R0):
        """grubość materiału: brzeg zawija się do środka"""
        P, t = self.P, self.t
        i, inv = np.unique(b, return_inverse=True); e = inv.reshape(-1, 2)
        d = np.zeros((len(i), 3))
        fc = np.cross(P[b[:, 1]] - P[b[:, 0]], (N[b[:, 0]] + N[b[:, 1]]) / 2)
        for k in (0, 1):
            np.add.at(d, e[:, k], fc)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
        n = len(i)
        k = lim[i]; isl = np.where(k.max(1) > 0.5, 2 + (k[:, 1] > k[:, 0]), np.where(np.abs(cu[i, 0, 0]) > np.abs(cu[i, 4, 0]) * 1.1, 4, R0[i, 0] < 0)).astype(int)
        uv = cu[i, isl]
        Q = np.r_[P[i], P[i] + d * 0.0006 - N[i] * lip * 0.5, P[i] - d * 0.0004 - N[i] * lip]
        NN = np.r_[(N[i] + d) / 1.414, d, (d - N[i]) / 1.414]
        F = np.concatenate([np.r_[np.c_[e[:, 0] + a, e[:, 1] + a + n, e[:, 1] + a], np.c_[e[:, 0] + a, e[:, 0] + a + n, e[:, 1] + a + n]] for a in (0, n)])
        c = np.cross(Q[F[:, 1]] - Q[F[:, 0]], Q[F[:, 2]] - Q[F[:, 0]])
        if (c * NN[F].mean(1)).sum() < 0:
            F = F[:, ::-1]
        sl = slot if np.isscalar(slot) else np.tile(slot[i], 3)
        t.o.add(Q, np.r_[uv, uv + [0, 0.002], uv + [0, 0.004]], sl, fab, self.four(np.tile(i, 3)), [F, None, None], 0.86, NN)

    def four(self, v):
        """cztery najsilniejsze kości punktu"""
        G = self.G[v].copy()
        for a, b in ((FOOT_L, SHIN_L), (FOOT_R, SHIN_R)):
            G[:, b] += G[:, a]; G[:, a] = 0
        G = self.t.stoi(self.P[v], G)
        o = np.argsort(-G, 1)[:, :5]
        g = np.take_along_axis(G, o, 1)
        w = np.maximum(g[:, :4] - g[:, 4:5], 0)
        return o[:, :4], w / np.maximum(w.sum(1, keepdims=True), 1e-9)

    def source(self):
        """naszywki (klapy, guziki, kieszenie) biorą wagi z tej warstwy, więc nie odstają przy ruchu"""
        from scipy.spatial import cKDTree
        m = np.unique(self.T)
        m = m[self.arm[m].max(1) < 0.5]
        self.t.wsrc = cKDTree(self.P[m]), self.G[m]
        return self
