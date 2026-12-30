"""Krawiec: ubrania z lat 30. szyte na przekrojach konkretnego ciała (funkcja podparcia obrysu + luz).

Każda część to regularna siatka, więc poziomy szczegółu powstają przez pomijanie wierszy i kolumn.
Kolory nadaje gra: wierzchołek niesie numer SLOTU (skóra, marynarka, krawat...), a nie barwę.
"""
import copy

import numpy as np
import trimesh
from scipy.ndimage import gaussian_filter1d
from scipy.spatial import cKDTree

from body import (ARM_L, ARM_R, CHEST, FOOT_L, FOOT_R, FORE_L, FORE_R, HAND_L, HAND_R, HEAD, JAW, LEG_L, LEG_R, LID,
                  NECK, PELVIS, SHIN_L, SHIN_R, SKIRT_L, SKIRT_R, SPINE, base)

SK, HR, TOP, TOP2, TIE, SHIRT, PANTS, SHOES, BLACK, METAL, EYE, TEETH, WHITE = range(13)
F_SKIN, F_MAIN, F_PLAIN, F_LEATHER, F_METAL, F_HAIR, F_EYE, F_FACE, F_FINE = range(9)
TAU = 2 * np.pi


def gauss(x, s):
    return np.exp(-(np.asarray(x) / s) ** 2)


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


class Out:
    """zbieracz: wierzchołki i listy trójkątów dla trzech poziomów szczegółu"""

    def __init__(self):
        self.P, self.N, self.uv, self.slot, self.fab, self.sh, self.b1, self.b2, self.w2, self.ed, self.b3, self.b4, self.w3, self.w4 = ([] for _ in range(14))
        self.F = [[], [], []]
        self.n = 0

    def add(self, P, uv, slot, fab, W, faces, sh=1.0, N=None, ed=None, face=None):
        n = len(P)
        self.ed.append(np.broadcast_to(np.clip((np.asarray(-0.5 if ed is None else ed, float) + 0.5) / 2, 0, 1), (n,)).copy())  # próg pasm: 0 = pełna powierzchnia
        self.P.append(P); self.uv.append(uv)
        self.slot.append(np.full(n, slot, np.uint8) if np.isscalar(slot) else slot.astype(np.uint8))
        self.fab.append(np.full(n, fab, np.uint8) if np.isscalar(fab) else fab.astype(np.uint8))
        self.sh.append(np.broadcast_to(np.asarray(sh, float), (n,)).copy())
        if len(W) == 2:  # cztery kości: numery (n, 4) i wagi (n, 4)
            for k, (a, b) in enumerate(((self.b1, None), (self.b2, self.w2), (self.b3, self.w3), (self.b4, self.w4))):
                a.append(W[0][:, k])
                if b is not None:
                    b.append(W[1][:, k])
        else:
            z = np.zeros(n); f = z if face is None else np.asarray(face, float); self.b1.append(W[0]); self.b2.append(W[1]); self.w2.append(W[2]); self.b3.append(f % 256); self.b4.append(f // 256);  # bez wag: numer kształtu mimiki (+1)
            self.w3.append(z); self.w4.append(z)
        if N is None:
            N = vnormals(P, faces[0])
        self.N.append(N)
        for k in range(3):
            if faces[k] is not None and len(faces[k]):
                self.F[k].append(np.asarray(faces[k]) + self.n)
        self.n += n

    def done(self):
        for a in ('P', 'N', 'uv', 'slot', 'fab', 'sh', 'b1', 'b2', 'w2', 'ed', 'b3', 'b4', 'w3', 'w4'):
            setattr(self, a, np.concatenate(getattr(self, a)))
        self.F = [np.concatenate(f) if f else np.zeros((0, 3), int) for f in self.F]
        return self


def vnormals(P, F):
    n = np.zeros_like(P)
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    for k in range(3):
        np.add.at(n, F[:, k], fn)
    l = np.linalg.norm(n, axis=1, keepdims=True)
    return n / np.maximum(l, 1e-12)


def grid_faces(nv, nu, sv, su, flip=False):
    r = list(range(0, nv, sv))
    c = list(range(0, nu, su))
    if r[-1] != nv - 1:
        r.append(nv - 1)
    if c[-1] != nu - 1:
        c.append(nu - 1)
    r, c = np.array(r), np.array(c)
    a = (r[:-1, None] * nu + c[None, :-1]).ravel()
    b = (r[:-1, None] * nu + c[None, 1:]).ravel()
    d = (r[1:, None] * nu + c[None, :-1]).ravel()
    e = (r[1:, None] * nu + c[None, 1:]).ravel()
    F = np.r_[np.c_[a, e, b], np.c_[a, d, e]]
    return F[:, ::-1] if flip else F


def grid_normals(P, closed):
    """gładkie normalne siatki nv x nu x 3 (przy closed kolumna 0 = ostatnia)"""
    du = np.empty_like(P)
    du[:, 1:-1] = P[:, 2:] - P[:, :-2]
    if closed:
        du[:, 0] = du[:, -1] = P[:, 1] - P[:, -2]
    else:
        du[:, 0], du[:, -1] = P[:, 1] - P[:, 0], P[:, -1] - P[:, -2]
    dv = np.gradient(P, axis=0)
    n = np.cross(dv, du)
    l = np.linalg.norm(n, axis=2, keepdims=True)
    return n / np.maximum(l, 1e-12)


class Tailor:
    def __init__(self, body, female=False, seed=1):
        self.b, self.fem = body, female
        self.rng = np.random.default_rng(seed)
        nb = 13380
        F = base()[2]
        self.Fb = F[(base()[4] == 'body')]
        self.P = body.P[:nb]
        self.G = body.G[:nb]
        G = self.G
        self.arm = G[:, [ARM_L, FORE_L, HAND_L]].sum(1), G[:, [ARM_R, FORE_R, HAND_R]].sum(1)
        self.leg = G[:, [LEG_L, SHIN_L, FOOT_L]].sum(1), G[:, [LEG_R, SHIN_R, FOOT_R]].sum(1)
        self.o = Out()
        p = body.piv
        self.ysh, self.xsh = p[ARM_L][1], p[ARM_L][0]
        self.yneck, self.yhip = p[NECK][1], p[LEG_L][1]
        self.ycrotch = self._crotch()
        self.k = self.ysh / 0.732  # skala wzrostu względem wzorca

    def _crotch(self):
        m = (np.abs(self.P[:, 0]) < 0.004) & (self.P[:, 1] < self.yhip + 0.05) & (self.P[:, 1] > self.yhip - 0.15)
        return self.P[m, 1].min()

    # ---- przekroje ciała
    def mesh(self, mask):
        f = self.Fb[mask[self.Fb].all(1)]
        return trimesh.Trimesh(self.P, np.r_[f[:, :3], f[:, [0, 2, 3]]], process=False)

    def support(self, mask, ys, nth=72, harm=9, sy=1.2, axis=1):
        """h[y, theta] i środki; harm = ile harmonicznych zostaje (gładkość obrysu)"""
        m = self.mesh(mask)
        th = np.arange(nth) / nth * TAU
        n = np.c_[np.sin(th), np.cos(th)]
        ax2 = (0, 2) if axis == 1 else (0, 1)
        lo, hi = m.vertices[m.faces.ravel()].min(0)[axis] + 1e-4, m.vertices[m.faces.ravel()].max(0)[axis] - 1e-4
        nrm, org = np.eye(3)[axis], np.zeros(3)
        H, C = [], []
        for y in ys:
            org[axis] = np.clip(y, lo, hi)
            seg = trimesh.intersections.mesh_plane(m, nrm, org)
            q = seg.reshape(-1, 3)[:, ax2] if len(seg) else np.zeros((1, 2))
            C.append((q.min(0) + q.max(0)) / 2)
            H.append((q @ n.T).max(0))
        C, H = np.array(C), np.array(H)
        if sy > 0 and len(ys) > 4:  # wygładzenie między wierszami: tkanina nie powtarza każdego mięśnia
            from scipy.ndimage import gaussian_filter1d
            H, C = gaussian_filter1d(H, sy, axis=0, mode='nearest'), gaussian_filter1d(C, sy, axis=0, mode='nearest')
        H = H - C @ n.T
        f = np.fft.rfft(H, axis=1)
        f[:, harm:] *= np.exp(-0.5 * (np.arange(f.shape[1] - harm) / 2.0) ** 2)
        return np.fft.irfft(f, nth, axis=1), C

    @staticmethod
    def ring(H, C, ys, nu, a0=-np.pi):
        """punkty obrysu p = h n + h' t w kątach równomiernych po długości łuku"""
        nth = H.shape[1]
        f = np.fft.rfft(H, axis=1)
        k = np.arange(f.shape[1])
        th = a0 + np.arange(4 * nth + 1) / (4 * nth) * TAU
        E = np.exp(1j * np.outer(k, th))
        w = np.full(len(k), 2.0); w[0] = 1
        h = ((f * w) @ E).real / nth
        d = ((f * w * 1j * k) @ E).real / nth
        x = h * np.sin(th) + d * np.cos(th) + C[:, :1]
        z = h * np.cos(th) - d * np.sin(th) + C[:, 1:]
        s = np.concatenate([np.zeros((len(ys), 1)), np.cumsum(np.hypot(np.diff(x), np.diff(z)), 1)], 1)
        # kolumny: stałe kąty (u jest wtedy pionową nitką tkaniny), a długość łuku idzie do uv
        idx = np.round(np.linspace(0, 4 * nth, nu + 1)).astype(int)
        P = np.stack([x[:, idx], np.repeat(np.asarray(ys)[:, None], nu + 1, 1), z[:, idx]], 2)
        mid = s[:, [2 * nth]]
        return P, s[:, idx] - mid, th[idx]

    def stoi(self, P, G):
        """okolice szyi: koszula, kołnierz, krawat, klapy i szalik mają tam te same wagi (zależne tylko od miejsca), więc nic się nie rozjeżdża, gdy głowa się obraca"""
        for a, b, q in ((LID, HEAD, 1), (JAW, HEAD, 1), (HEAD, NECK, 1), (NECK, CHEST, 0.88)):
            G[:, b] += G[:, a] * q; G[:, a] *= 1 - q
        c, k = self.b.piv[NECK], self.k
        z = smooth(0.066 * k, 0.042 * k, np.hypot(P[:, 0], P[:, 2] - c[2])) * smooth(self.yneck - 0.050 * k, self.yneck - 0.022 * k, P[:, 1])
        n = 0.10 * smooth(self.yneck - 0.012 * k, self.yneck + 0.020 * k, P[:, 1])
        G *= (1 - z)[:, None]; G[:, NECK] += z * n; G[:, CHEST] += z * (1 - n)
        return G

    def weights(self, P, mask=None, skirt=None):
        if isinstance(mask, str):  # naszywka: wagi z warstwy pod spodem
            d, i = self.wsrc[0].query(P, k=6)
            w = 1 / (d + 0.002) ** 2
            G = (self.wsrc[1][i] * (w / w.sum(1, keepdims=True))[..., None]).sum(1)
            G = self.stoi(P, G)
            o = np.argsort(-G, 1)[:, :5]; g = np.take_along_axis(G, o, 1); w = np.maximum(g[:, :4] - g[:, 4:], 0)
            return o[:, :4], w / np.maximum(w.sum(1, keepdims=True), 1e-9)
        m = np.arange(len(self.P)) if mask is None else np.flatnonzero(mask)
        d, i = cKDTree(self.P[m]).query(P, k=12)
        w = 1 / (d + 0.004) ** 2
        G = (self.G[m][i] * (w / w.sum(1, keepdims=True))[..., None]).sum(1)
        return top2(self.stoi(P, G))

    def skirt_weights(self, P, y0, y1):
        """poły i spódnice: góra na miednicy, niżej na kościach idących za udami"""
        G = np.zeros((len(P), 24))
        k = smooth(y0, y1, P[:, 1])
        l = smooth(-0.035, 0.035, P[:, 0])
        G[:, SKIRT_L], G[:, SKIRT_R], G[:, PELVIS] = k * l, k * (1 - l), 1 - k
        return top2(G)

    # ---- części
    def tube(self, P, s, slot, fab, W, lod=((1, 1), (2, 2), (4, 4)), uv=None, sh=1.0, flip=False, closed=True):
        nv, nu = P.shape[:2]
        N = grid_normals(P, closed)
        if closed:  # rura: normalne na zewnątrz osi, niezależnie od kierunku wierszy
            c = P[:, :-1].mean(1, keepdims=True)
            flip = ((P - c) * N).sum() < 0
        if flip:
            N = -N
        U = np.stack([s, np.repeat(P[:, nu // 2, 1][:, None], nu, 1)], 2) if uv is None else uv
        fc = [grid_faces(nv, nu, *l, flip) if l else None for l in lod]
        self.o.add(P.reshape(-1, 3), U.reshape(-1, 2), slot, fab, W, fc, np.asarray(sh).ravel() if np.ndim(sh) else sh, N.reshape(-1, 3))

    def wrinkle(self, P, amp, k=(2, 5), fy=(20, 60), tilt=25.0, seed=0):
        """fałdy: kilka fal o losowych nachyleniach, okresowych po obwodzie"""
        r = np.random.default_rng(seed)
        nv, nu = P.shape[:2]
        th = np.linspace(-np.pi, np.pi, nu)[None, :]
        y = P[..., 1]
        d = np.zeros((nv, nu))
        for _ in range(7):
            kk, f, ph = r.integers(*k), r.uniform(*fy) / self.k, r.uniform(0, TAU)
            t = y * f + kk * th * r.choice([-1, 1]) + ph + 0.8 * np.sin(th * r.integers(1, 3) + y * tilt + ph)
            d += np.sin(t) * r.uniform(0.5, 1)
        return P + grid_normals(P, True) * (d / 7 * amp)[..., None]

    def patch(self, sf, left, right, off, slot, fab=F_MAIN, nu=5, nv=None, edge=0.0016, lod=(1, 1, 0), sh=1.0, curl=0.0, sm=0, off2=None):
        """naszywka na powierzchni sf(a, y): left/right = łamane [(a, y)...] tej samej długości, od góry do dołu"""
        left, right = np.array(left, float), np.array(right, float)
        L = np.r_[0, np.cumsum(np.hypot(*np.diff((left + right) / 2, axis=0).T))]
        nv = nv or max(3, int(L[-1] / 0.012) + 1)
        t = np.unique(np.r_[np.linspace(0, L[-1], nv), L])
        if edge:
            t = np.unique(np.r_[t, min(edge, L[-1] / 3), L[-1] - min(edge, L[-1] / 3)])
        lf = np.c_[np.interp(t, L, left[:, 0]), np.interp(t, L, left[:, 1])]
        rt = np.c_[np.interp(t, L, right[:, 0]), np.interp(t, L, right[:, 1])]
        wid = np.maximum(np.hypot(*(rt - lf).T), 1e-6)
        u0 = np.linspace(0, 1, nu)
        rows = []
        for i in range(len(t)):
            e = min(edge / wid[i], 0.25) if edge else 0
            u = np.r_[0, e, u0[1:-1], 1 - e, 1] if edge else u0
            u = np.sort(np.clip(u, 0, 1))
            q = lf[i] + (rt[i] - lf[i]) * u[:, None]
            o = np.full(len(u), off if off2 is None else off + (off2 - off) * smooth(0.45, 0.95, t[i] / L[-1])) + curl * np.sin(u * np.pi)
            if edge:
                o[[0, -1]] = -0.0006
                if i in (0, len(t) - 1):
                    o[:] = -0.0006
            rows.append(sf(q[:, 0], q[:, 1], o))
        P = np.array(rows)
        P0 = P.copy()
        for _ in range(sm):  # sztywny materiał nie powtarza drobnych fałd warstwy pod spodem
            Z = P.copy()
            Z[1:-1] = (P[:-2] + P[2:]) / 2; Z[:, 1:-1] = Z[:, 1:-1] * 0.5 + (P[:, :-2] + P[:, 2:]) / 4
            P[2:-2, 2:-2] = P[2:-2, 2:-2] * 0.4 + Z[2:-2, 2:-2] * 0.6
        if sm:  # ale nigdy pod nią
            from scipy.ndimage import gaussian_filter, maximum_filter
            N0 = grid_normals(P0, False)
            if (N0[..., 2] * (P0[..., 2] - self.cz(P0[len(P0) // 2, 0, 1]))).sum() < 0:
                N0 = -N0
            d = np.maximum(((P0 - P) * N0).sum(2), 0)
            d = gaussian_filter(maximum_filter(d, 3), 1.0)
            d[[0, -1]] = 0; d[:, [0, -1]] = 0
            P += N0 * d[..., None]
        n = grid_normals(P, False)
        ref = P[len(P) // 2, P.shape[1] // 2]
        c = np.array([0, ref[1], self.cz(ref[1])])
        flip = (n[len(P) // 2, P.shape[1] // 2] @ (ref - c)) < 0
        s = np.cumsum(np.r_[np.zeros((1, P.shape[1])), np.linalg.norm(np.diff(P, axis=0), axis=2)], 0)
        us = np.cumsum(np.c_[np.zeros(len(P)), np.linalg.norm(np.diff(P, axis=1), axis=2)], 1)
        fc = [(1, 1), (max(1, 2 * lod[1]), 2) if lod[1] else None, (4, 4) if lod[2] else None]
        self.tube(P, us, slot, fab, self.weights(P.reshape(-1, 3), 'szata'), fc, np.stack([us, -s], 2), sh, flip, False)
        return P, n * (-1 if flip else 1)

    def cz(self, y):
        return float(np.interp(y, self.ty, self.tcz))

    def surface(self, P, s, ys):
        """współrzędne krawieckie: a = długość łuku od środka przodu, y = wysokość"""
        N = grid_normals(P, True)
        ys = np.asarray(ys)
        order = np.argsort(ys)

        def sf(a, y, off):
            a, y = np.broadcast_arrays(np.asarray(a, float), np.asarray(y, float))
            yy = np.clip(y, ys[order[0]], ys[order[-1]])
            j = np.clip(np.searchsorted(ys[order], yy) - 1, 0, len(ys) - 2)
            t = (yy - ys[order][j]) / (ys[order][j + 1] - ys[order][j])
            out = np.empty(a.shape + (3,))
            for i in np.ndindex(a.shape):
                r0, r1 = order[j[i]], order[j[i] + 1]
                q = []
                for r in (r0, r1):
                    q.append([np.interp(a[i], s[r], c[r]) for c in (P[..., 0], P[..., 1], P[..., 2], N[..., 0], N[..., 1], N[..., 2])])
                q = np.array(q[0]) * (1 - t[i]) + np.array(q[1]) * t[i]
                n = q[3:] / max(np.linalg.norm(q[3:]), 1e-9)
                out[i] = q[:3] + n * np.broadcast_to(off, a.shape)[i]
            return out
        return sf

    @property
    def torso_mask(self):
        return (self.arm[0] + self.arm[1] < 0.5) & (self.P[:, 1] > self.ycrotch - 0.02) & (self.G[:, [HEAD, JAW, LID]].sum(1) < 0.5)

    @property
    def trunk_mask(self):
        return (self.arm[0] + self.arm[1] < 0.5) & (self.G[:, [HEAD, JAW, LID]].sum(1) < 0.5)

    def torso(self, ys, ease, slot, fab=F_MAIN, nu=56, pad=0.0, hem=None, neckline=None, fold=0.0012, flare=None, seed=0, lod=((1, 1), (2, 2), (4, 4)), sh=1.0, pleat=0.0, npl=9, cols=None, armhole=None, vee=None):
        """tułów od góry (ys malejące); ease(y) luz, pad: poduszki na ramionach, hem/neckline(theta): podniesienie
        dołu i obniżenie góry, pleat: fałdy spódnicy, cols: (kąt od, do) dla fartucha"""
        ys = np.asarray(ys, float)
        yd = np.linspace(ys[0], ys[-1], max(60, 2 * len(ys)))
        H, C = self.support(self.trunk_mask, np.maximum(yd, 0.09 * self.k), sy=1.8)
        th = np.arange(H.shape[1]) / H.shape[1] * TAU
        n2 = np.c_[np.sin(th), np.cos(th)]
        Ha = H + C @ n2.T  # poniżej bioder tkanina zwisa prosto, nie opina ud
        ih = int(np.argmin(np.abs(yd - (self.yhip + 0.005))))
        if ih < len(yd) - 2:
            Ha[ih:] = np.maximum.accumulate(Ha[ih:], axis=0)
            C[ih:] = C[ih]
            H = Ha - C @ n2.T
        H = H + np.array([ease(y) + (flare(y) if flare else 0) for y in yd])[:, None]
        H += 0.0085 * gauss(yd - (self.ysh - 0.055), 0.035)[:, None] * np.abs(np.sin(th)) ** 2  # pod pachą tułów sięga w głąb rękawa
        if pad:  # poszerzenie barku: tylko na boki i tylko przy ramieniu
            H += pad * gauss(yd - (self.ysh + 0.006), 0.030)[:, None] * np.abs(np.sin(th)) ** 3
        if pleat:
            H += pleat * smooth(self.yhip + 0.04, ys[-1], yd)[:, None] * (np.cos(npl * th + 0.6 * np.sin(2 * th)) * 0.6 + 0.2 * np.cos((npl * 2 - 3) * th + 1))[None, :]
        Pd, sd, tt = self.ring(H, C, yd, nu)
        self.ty, self.tcz = yd[::-1], C[::-1, 1]
        full = self.surface(Pd, sd, yd)
        c = np.arange(nu + 1)
        if cols:
            c = c[(tt >= cols[0]) & (tt <= cols[1])]
        t0 = neckline(tt[c]) if neckline else np.zeros(len(c))
        t1 = hem(tt[c]) if hem else np.zeros(len(c))
        f = (ys[0] - ys) / (ys[0] - ys[-1])
        Y = (ys[0] - t0)[None, :] + f[:, None] * ((ys[-1] + t1) - (ys[0] - t0))[None, :]
        P = np.stack([[np.interp(Y[:, j], yd[::-1], Pd[::-1, i, k]) for k in range(3)] for j, i in enumerate(c)]).transpose(2, 0, 1)
        s = np.stack([np.interp(Y[:, j], yd[::-1], sd[::-1, i]) for j, i in enumerate(c)], 1)
        if fold and not cols:
            P = self.wrinkle(P, fold, seed=seed)
        if armhole:  # wycięcie na rękaw: bok ścięty płaszczyzną, z której wychodzi rękaw koszuli
            fx = lambda y: self.xsh - armhole - 0.007 * self.k * gauss(y - (self.ysh - 0.042 * self.k), 0.022) + 0.9 * np.clip(self.ysh - 0.072 * self.k - y, 0, 1)
            self.arm_fx = lambda y: np.minimum(fx(y), self.xsh - armhole)
            for sg in (1, -1):  # lamówka na krawędzi wycięcia: przód do góry, przez bark, tyłem w dół
                fr, bk = [], []
                for row in P[::-1]:
                    x, y, z = row[:-1].T
                    x = x * sg
                    if y.mean() < self.ysh - 0.080 * self.k or x.max() < fx(y.mean()):
                        continue
                    i = np.flatnonzero((x[:-1] < fx(y[:-1])) != (x[1:] < fx(y[1:])))
                    e = [(np.interp(0, *zip(*sorted(((x[j] - fx(y[j]), y[j]), (x[j + 1] - fx(y[j + 1]), y[j + 1]))))), np.interp(0, *zip(*sorted(((x[j] - fx(y[j]), z[j]), (x[j + 1] - fx(y[j + 1]), z[j + 1])))))) for j in i]
                    if len(e) >= 2:
                        e.sort(key=lambda q: q[1])
                        bk.append(e[0]); fr.append(e[-1])
                L = np.array(fr + bk[::-1])
                d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]
                L = np.stack([np.interp(np.linspace(0, d[-1], 60), d, L[:, c]) for c in (0, 1)], 1)
                L = gaussian_filter1d(L, 2.2, axis=0, mode='nearest')[::2]
                C3 = np.c_[sg * (fx(L[:, 0]) + 0.0005), L]
                tn = np.gradient(C3, axis=0); tn /= np.linalg.norm(tn, axis=1, keepdims=True)
                n1 = np.array([sg, 0, 0.0]) - tn * (tn @ np.array([sg, 0, 0.0]))[:, None]; n1 /= np.linalg.norm(n1, axis=1, keepdims=True)
                n2_ = np.cross(tn, n1)
                th_ = np.linspace(0, TAU, 9)
                Bd = C3[:, None] + 0.0042 * (n1[:, None] * np.cos(th_)[None, :, None] * 0.9 + n2_[:, None] * np.sin(th_)[None, :, None] * 1.1)
                sd_ = np.repeat(th_[None] * 0.004, len(C3), 0)
                self.tube(Bd, sd_, slot, fab, self.weights(Bd.reshape(-1, 3), self.torso_mask), ((1, 1), (2, 2), None), sh=0.9)
            P[..., 0] = np.clip(P[..., 0], -fx(P[..., 1]), fx(P[..., 1]))
        if vee:  # wycięcie marynarki: materiał pod gorsem cofnięty, żeby przy ruchu nie przebijał przez koszulę
            yb, yv, av = vee
            f = np.clip((P[..., 1] - yb) / (yv - yb), 0, 1.2)
            P[..., 2] -= 0.0055 * smooth(av * f ** 0.9 + 0.002, av * f ** 0.9 - 0.006, np.abs(s)) * (P[..., 1] > yb) * (P[..., 2] > 0)
        q = P.reshape(-1, 3)
        sk = self.skirt_weights(q, self.yhip + 0.035, self.yhip - 0.05)
        W = self.weights(q, self.torso_mask)
        low = q[:, 1] < self.yhip + 0.035
        W = tuple(np.where(low, a, b) for a, b in zip(sk, W))
        if callable(slot):
            slot = slot(q)
        n = grid_normals(P, not cols)
        flip = (n * (P - np.stack([np.interp(P[..., 1], self.ty, C[::-1, i]) for i in (0, 1)], -1)[..., [0, 0, 1]] * [1, 0, 1]) * [1, 0, 1]).sum() < 0
        self.tube(P, s, slot, fab, W, lod, uv=np.stack([s, P[..., 1]], 2), sh=sh, closed=not cols, flip=flip)
        return full, P, s

    def under(self, slot, fab=F_MAIN, off=0.0012, y0=0.115, y1=0.014):
        """warstwa pod szwem rękawa: skóra tułowia i ramienia odsunięta o włos, żeby w szwie nie było dziury"""
        v, vt, F, Fu, g = base()
        f = F[g == 'body']
        y, x = self.P[:, 1], np.abs(self.P[:, 0])
        ok = (y > self.ysh - y0 * self.k) & (y < self.ysh + y1 * self.k) & (x > self.xsh - 0.034 * self.k) & (self.G[:, [FORE_L, FORE_R, HAND_L, HAND_R, HEAD]].sum(1) < 0.05)
        f = f[ok[f].all(1)]
        T = np.r_[f[:, [0, 1, 2]], f[:, [0, 2, 3]]]
        i, T = np.unique(T, return_inverse=True); T = T.reshape(-1, 3)
        P = self.P[i]; N = vnormals(P, T)
        if (N[:, 0] * P[:, 0]).sum() < 0:
            N = -N; T = T[:, ::-1]
        o = np.argsort(-self.G[i], 1)
        self.o.add(P + N * off, P[:, [2, 1]], slot, fab, top2(self.G[i]), [T, None, None], 0.92, N)

    def neck_probe(self):
        """czysty przekrój szyi i jej oś (szyja jest pochylona do przodu)"""
        m = (self.G[:, [HEAD, JAW, LID]].sum(1) < 0.97) & (self.arm[0] + self.arm[1] < 0.3) & (self.P[:, 1] > self.yneck - 0.05)
        yy = self.yneck + np.array([0.016, 0.024, 0.032]) * self.k
        H, C = self.support(m, yy, sy=0, harm=5)
        self.nk = H.mean(0), C[1], (C[2] - C[0]) / (yy[2] - yy[0]), yy[1], m

    def neck_ring(self, y0, y1, r0, r1, a0, a1, slot, fab, nu=22, nv=4, roll=0.0, sh=1.0, dip=0.0, points=0.0, back=0.0, taper=0.0, spread=0.0, tip=0.0, lod=((1, 1), (1, 2), None)):
        """pas wokół szyi od kąta a0 do a1 (0 = przód): kołnierz; r = odstęp od szyi, points: długość rogów, spread: rozchylenie ku dołowi"""
        if not hasattr(self, 'nk'):
            self.neck_probe()
        H0, C0, dC, yc, m = self.nk
        ys = np.linspace(y0, y1, nv)
        H = H0[None, :] + np.linspace(r0, r1, nv)[:, None] + roll * np.sin(np.linspace(0, np.pi, nv))[:, None]
        C = C0 + (ys - yc)[:, None] * dC
        P, s, tt = self.ring(H, C, ys, 96)
        a = np.linspace(a0, a1, nu)
        sq = spread * np.linspace(0, 1, nv)[:, None] * gauss(np.minimum(np.abs(a - a0), np.abs(a - a1)), 0.45) * np.sign(np.pi - a)
        # kąt biegunowy (nie kąt normalnej: na płaskich bokach szyi ten stoi w miejscu i pas by się rozrywał)
        ph = np.arctan2(P[:, :-1, 0] - C[:, None, 0], P[:, :-1, 2] - C[:, None, 1])
        Q = np.stack([[np.interp((a + sq[r]) % TAU, ph[r] % TAU, P[r, :-1, c], period=TAU) for c in range(3)] for r in range(nv)]).transpose(0, 2, 1)
        w = (a + np.pi) % TAU - np.pi
        v = np.linspace(0, 1, nv)[:, None]
        if taper:  # końce kołnierza kładą się na klapach zamiast odstawać
            q = 1 - taper * (1 - smooth(abs(a0), abs(a0) + 0.9, np.abs(w)))[None, :] * v
            top = Q[:1, :, [0, 2]]
            Q[..., [0, 2]] = top + (Q[..., [0, 2]] - top) * q[..., None]
        Q[..., 1] -= dip * gauss(w, 0.9)[None, :] - back * (1 - np.cos(w))[None, :] * 0.5
        Q[..., 1] -= points * v ** 1.2 * (np.clip(1 - (np.abs(w) - abs(a0)) / 1.25, 0, 1) ** 1.25)[None, :]  # róg z przodu, brzeg prosto ku karkowi
        if tip:  # rogi kładą się na piersi, która wychodzi przed szyję
            Q[..., 2] += tip * v ** 1.3 * (np.clip(1 - (np.abs(w) - abs(a0)) / 1.35, 0, 1))[None, :]
        us = np.cumsum(np.c_[np.zeros(nv), np.linalg.norm(np.diff(Q, axis=1), axis=2)], 1)
        n = grid_normals(Q, False)[nv // 2, nu // 2]
        flip = n @ ((Q[nv // 2, nu // 2] - np.array([C0[0], y0, C0[1]])) * [1, 0, 1]) < 0
        U = np.stack([us, np.repeat(ys[:, None], nu, 1)], 2)
        self.tube(Q, us, slot, fab, self.weights(Q.reshape(-1, 3), m), lod, uv=U, sh=sh, flip=flip, closed=False)
        return Q

    def sleeve(self, side, y_end, ease, slot, fab=F_MAIN, nu=20, nv=34, fold=0.0022, cap=0.004, wide=0.0, seed=0, lod=((1, 1), (2, 2), (4, 4)), puff=0.0):
        sg = 1 - 2 * side
        x = self.P[:, 0] * sg
        # od barku w dół; kawałek klatki przy pasze wchodzi pod tułów i zamyka szparę
        m = ((self.arm[side] > 0.30) | ((x > self.xsh - 0.020) & (self.P[:, 1] > self.ysh - 0.045))) & (self.G[:, [HAND_L, HAND_R][side]] < 0.9) & (x > self.xsh - 0.040)
        top = self.P[m & (x > self.xsh - 0.006), 1].max()
        t = np.linspace(0, 1, nv)
        ys = top - 0.0005 - (top - y_end) * (0.35 * t ** 1.8 + 0.65 * t)
        H, C = self.support(m, ys, nth=48, harm=6, sy=0.9)
        el = self.b.piv[FORE_L][1]
        H = H + ease + wide * smooth(self.ysh, y_end, ys)[:, None] + puff * (gauss(ys - self.ysh + 0.03, 0.035))[:, None]
        H[0] *= 0.02; H[1] *= 0.60; H[2] *= 0.88
        ys = ys + cap * gauss(np.arange(nv), 2.5)
        P, s, tt = self.ring(H, C, ys, nu)
        # fałdy zbierają się w zgięciu łokcia i nad mankietem
        k = 0.45 * smooth(top - 0.02, top - 0.09, ys) + 1.0 * gauss(ys - el, 0.045) + 0.7 * gauss(ys - y_end, 0.035)
        Q = self.wrinkle(P, 1.0, k=(1, 3), fy=(70, 150), seed=seed + side)
        P = P + (Q - P) * (fold * k)[:, None, None]
        W = self.weights(P.reshape(-1, 3), m)
        if hasattr(self, 'arm_fx'):  # kamizelka: główka rękawa nie wychodzi poza wycięcie
            P[..., 0] = sg * np.maximum(P[..., 0] * sg, self.arm_fx(P[..., 1]) + 0.0014)
        self.tube(P, s, slot, fab, W, lod)
        return P

    def cuff(self, side, y0, y1, ease, slot, fab=F_PLAIN, nu=16, lod=((1, 1), (1, 2), None)):
        m = (self.arm[side] > 0.5)
        ys = np.linspace(y0, y1, 4)
        H, C = self.support(m, ys, nth=48, harm=4, sy=0)
        H = H.mean(0, keepdims=True).repeat(4, 0) + ease
        H[-1] -= 0.004
        P, s, _ = self.ring(H, C, ys, nu)
        self.tube(P, s, slot, fab, self.weights(P.reshape(-1, 3), m), lod)

    def leg_lines(self, na, waist, ease, bottom, y_end, short):
        """linie nogawki jak w kroju z lat 30.: bok spada pionowo z biodra, wnętrze od kroku, przód i tył proste; -> y, x wewn., x zewn., z tył, z przód"""
        k, p = self.k, self.b.piv
        ys = np.linspace(0.06 * k, waist, 60)
        B = []
        msh = self.mesh(na)
        for y in ys:
            q = trimesh.intersections.mesh_plane(msh, [0, 1, 0], [0, y, 0]).reshape(-1, 3)
            q = q[q[:, 0] > 0]
            B.append([q[:, 0].min(), q[:, 0].max(), q[:, 2].min(), q[:, 2].max()])
        B = np.array(B)
        e = 0.0036 + 0.12 * ease
        yk, yc = p[SHIN_L][1], self.ycrotch
        up = ys > yc - 0.06 * k  # biodro z pośladkiem: stąd materiał spada
        X, Z0, Z1 = B[up, 1].max() + e, B[(ys > yc - 0.02) & (ys < yc + 0.06 * k), 2].min() - e, B[(ys > yc - 0.03 * k) & (ys < yc + 0.03 * k), 3].max() + e
        if short:
            f = lambda a, b: np.interp(ys, [y_end, yc], [b, a])
            return ys, f(0.0015, 0.0060), f(X, X + 0.008), f(Z0 + 0.004, Z0 - 0.002), f(Z1, Z1 + 0.006)
        fx = p[FOOT_L][0]
        f = lambda *v: np.interp(ys, [0.03 * k, yk, yc - 0.05 * k, yc], v)
        h = bottom / 0.0415 * k
        xo = f(fx + 0.0345 * h, p[SHIN_L][0] + 0.0395 * h, X - 0.0010, X)
        xi = f(fx - 0.0345 * h, p[SHIN_L][0] - 0.0385 * h, 0.0085 * k, 0.0010)
        zf = f(0.0440 * h, 0.0545 * h, Z1 - 0.001, Z1)
        zb = f(-0.0480 * h, -0.0440 * h, Z0 + 0.006 * k, Z0 + 0.001)
        s = 0.004
        return ys, np.minimum(xi, np.where(ys < yc - 0.04 * k, B[:, 0] - s, xi)), np.maximum(xo, B[:, 1] + s), np.minimum(zb, B[:, 2] - s), np.maximum(zf, B[:, 3] + s)

    def trousers(self, slot=PANTS, fab=F_MAIN, waist=None, ease=0.010, bottom=0.0400, cuff=True, y_end=0.018, seed=5, short=False):
        """spodnie z wysokim stanem: jeden kawałek od pasa do butów, z kantem, naddatkiem długości i mankietem"""
        from szata import Szata, body_sdf
        k, p = self.k, self.b.piv
        waist = waist or self.yhip + 0.115 * k
        na = self.arm[0] + self.arm[1] < 0.5
        g = Szata(self, na & (self.P[:, 1] < waist + 0.03) & (self.P[:, 1] > 0.026 * k))
        g.cut(waist - g.P[:, 1])
        lo = y_end if short else 0.050 * k
        g.cut(g.P[:, 1] - lo)
        y = g.P[:, 1]
        sd = body_sdf(self, na & (self.P[:, 1] < waist + 0.05), 'nogi')
        g.taut(sd, 0.0030 + 0.12 * ease * smooth(self.yhip, self.yhip - 0.1, y), it=45)
        L = self.leg_lines(na, waist, ease, bottom, y_end, short)
        # biodra: materiał opada prosto z najszerszego miejsca, a nie po udach
        dn = self.ycrotch + (0.002 - 0.050 * smooth(0.014, 0.050, np.abs(g.P[:, 0]))) * k  # w kroku materiał wchodzi między nogi
        g.hull(lambda y: 0.0032 + 0.12 * ease, smooth(dn, dn + (0.045 - 0.019 * smooth(0.014, 0.050, np.abs(g.P[:, 0]))) * k, g.P[:, 1]), drop=self.yhip + 0.05 * k)
        y = g.P[:, 1]; sg = np.where(g.P[:, 0] > 0, 1, -1)
        xi, xo, zb, zf = (np.interp(y, L[0], l) for l in L[1:])
        cx, cz, hw, hd = (xi + xo) / 2, (zb + zf) / 2, (xo - xi) / 2, (zf - zb) / 2
        v = np.c_[g.P[:, 0] * sg - cx, g.P[:, 2] - cz]
        r = np.maximum(np.hypot(v[:, 0] / hw, v[:, 1] / hd), 1e-6)
        a = np.arctan2(v[:, 0] / hw, v[:, 1] / hd)
        w = smooth(self.ycrotch + 0.012, self.ycrotch - 0.028, y)
        R = 1.0
        if not short:  # zaprasowany kant z przodu i z tyłu
            R = R + 0.095 * (gauss(a, 0.15) + gauss(np.abs(a) - np.pi, 0.15))
        d = v * (np.maximum(R / r - 1, 0) * w)[:, None]
        g.P[:, 1] -= 0.009 * k * gauss(g.P[:, 0], 0.022 * k) * gauss(y - self.ycrotch, 0.020 * k)  # krok niżej niż ciało
        g.P = g.P + np.c_[d[:, 0] * sg, 0 * y, d[:, 1]]
        g.P[:, 0] = np.where(w > 0.5, sg * np.maximum(np.abs(g.P[:, 0]), 0.0014), g.P[:, 0])
        q = np.array([p[FOOT_L], p[SHIN_L], p[LEG_L]])
        if not short:  # nogawka sięga na but
            g.P[:, 1] = np.where(y < 0.17 * k, y - (lo - y_end) * smooth(0.17 * k, lo, y), y)
        y = g.P[:, 1]
        g.hx = q[2, 0] * smooth(self.yhip + 0.05, self.yhip, y)
        g.mark(legs=True)
        kant = 60 * w * (gauss(a, 0.14) + gauss(np.abs(a) - np.pi, 0.14)) * (not short)
        shoe = 0.0032 + 0.0085 * smooth(0.135 * k, 0.100 * k, y)
        rim = 40 * smooth(0.030 * k, 0.020 * k, y) * (not short)
        # naddatek długości zbiera się nad butem i trochę w kolanie; udo wisi gładko
        lv = 0.002 + 0.006 * gauss(y - q[1, 1], 0.05 * k) + 0.020 * gauss(y - 0.075 * k, 0.032 * k)
        g.sim(sd, lu=1 + 0.006 * w, lv=1 + (lv if not short else 0.01) * smooth(self.ycrotch, self.ycrotch - 0.08, y), thick=shoe, pin=y > waist - 0.012 * k,
              anc=30 * smooth(self.yhip - 0.03, self.yhip + 0.04, y) + 9 * smooth(0.07 * k, 0.13 * k, y) + 9 + kant + rim, floor=0.0095 if not short else -1, seed=seed, bend=1.4e-8, time=0.6)
        g.emit(slot, fab, (5200, 850, 180), lip=0.0024, legs=True)
        if cuff and not short:
            c = copy.copy(g)
            c.cut(y_end + 0.0225 * k - c.R0[:, 1])
            c.P = c.P + c.N * 0.0024
            c.emit(slot, fab, (1100, 200, None), lip=0.0026, sh=0.95, legs=True)

    def bone(self, P, b):
        n = P.size // 3
        return np.full(n, b), np.full(n, b), np.zeros(n)

    def shoes(self, slot=SHOES, fab=F_LEATHER, top=0.052, heel=0.0, low=False):
        for side in (0, 1):
            sg = 1 - 2 * side
            f = (FOOT_L, FOOT_R)[side]
            m = (self.G[:, [f, (SHIN_L, SHIN_R)[side]]].sum(1) > 0.5) & (self.P[:, 1] < (0.040 if low else 0.075) * self.k)
            q = self.P[m]
            z0, z1 = q[:, 2].min() - 0.004, q[:, 2].max() + 0.008
            t = np.linspace(0, 1, 22)
            zs = z0 + (z1 - z0) * (0.5 - 0.5 * np.cos(np.pi * t)) ** 0.9
            H, C = self.support(m, np.clip(zs, z0 + 0.012, z1 - 0.022), nth=48, harm=7, sy=0.9, axis=2)
            H += 0.0032
            tip = np.sqrt(np.clip((z1 - zs) / 0.022, 0, 1) * (2 - np.clip((z1 - zs) / 0.022, 0, 1)))
            bk = np.sqrt(np.clip((zs - z0) / 0.012, 0, 1) * (2 - np.clip((zs - z0) / 0.012, 0, 1)))
            H *= (np.maximum(tip, 0.02) * (0.25 + 0.75 * bk))[:, None]
            P, s, _ = self.ring(H, C, zs, 22)
            P = P[..., [0, 2, 1]]  # przekrój był w (x, y), a oś w z
            P[..., 1] = np.maximum(P[..., 1], 0.0075)
            yt = P[..., 1]
            lace = gauss(P[..., 0] - C[:, :1], 0.010) * smooth(0.02, 0.035, yt) * ((np.sin(zs * 420)[:, None] > 0.2) * 1.0) * smooth(z0 + 0.07, z0 + 0.09, zs)[:, None] * (1 - smooth(z1 - 0.055, z1 - 0.045, zs))[:, None]
            self.tube(P, s, slot, fab, self.bone(P, f), ((1, 1), (2, 2), (4, 4)), uv=np.stack([P[..., 0] * 2 + P[..., 1], P[..., 2]], 2), sh=1 - 0.35 * lace * (0 if low else 1), flip=True)
            # podeszwa z rantem i obcasem
            out = P.copy()
            c = C[:, None, :1]
            S_ = np.stack([np.concatenate([(P[..., 0].min(1) - 0.0022)[:, None], (P[..., 0].min(1) - 0.0022)[:, None], (P[..., 0].max(1) + 0.0022)[:, None], (P[..., 0].max(1) + 0.0022)[:, None]], 1),
                           np.tile([0.0, 0.0085, 0.0085, 0.0], (len(zs), 1)), np.repeat(zs[:, None], 4, 1)], 2)
            S_[..., 1] += (np.where(zs < z0 + 0.045, 0, 0.0035))[:, None] * np.array([1, 0, 0, 1])
            self.tube(S_, S_[..., 0], BLACK, F_LEATHER, self.bone(S_, f), ((1, 1), (3, 1), None), sh=0.75, closed=False, flip=False)
            del out, c

    def disc(self, p, n, r, slot, fab, h=0.0016):
        """guzik albo znaczek w dowolnym miejscu: punkt, normalna, promień"""
        n = n / np.linalg.norm(n)
        u = np.cross([0, 1.0, 0], n); u /= np.linalg.norm(u); v = np.cross(n, u)
        a = np.linspace(0, TAU, 11)
        P = np.array([p + n * (0.0006 + h * z) + np.outer(np.cos(a), u) * r * q + np.outer(np.sin(a), v) * r * q for q, z in ((1.0, -0.3), (0.96, 0.7), (0.75, 1.0), (0.02, 1.05))])
        m = grid_normals(P, True)
        self.tube(P, P[..., 0], slot, fab, self.weights(P.reshape(-1, 3), self.nk[4]), ((1, 1), None, None), flip=(m[1:3] @ n).sum() < 0)

    def button(self, sf, a, y, r=0.0042, slot=BLACK, fab=F_LEATHER, off=0.003):
        c = sf(np.array([a]), np.array([y]), 0.0)[0]
        n = sf(np.array([a]), np.array([y]), 1.0)[0] - c
        t = np.cross([0, 1.0, 0], n); t /= np.linalg.norm(t)
        b = np.cross(n, t)
        rows = []
        for rr, h in ((1.0, 0.0), (1.0, 0.7), (0.72, 1.0), (0.0, 0.85)):
            an = np.linspace(0, TAU, 9)
            rows.append(c + (np.cos(an)[:, None] * t + np.sin(an)[:, None] * b) * r * rr + n * off * h)
        P = np.array(rows)
        self.tube(P, P[..., 0], slot, fab, self.weights(P.reshape(-1, 3), 'szata'), ((1, 1), None, None), flip=False)

    # ---- skóra odsłonięta spod ubrania
    def skin(self, keep, lods):
        pass


def top2(G):
    """dwie najsilniejsze kości; odjęcie trzeciej wagi usuwa skok tam, gdzie para się zmienia (inaczej tkanina się strzępi)"""
    o = np.argsort(-G, 1)[:, :3]
    a, b, c = np.take_along_axis(G, o, 1).T
    a, b = a - c * 0.999, b - c
    return o[:, 0], o[:, 1], np.where(a + b > 0, b / np.maximum(a + b, 1e-9), 0)


def no_bone(W, a, b):
    return np.where(W[0] == a, b, W[0]), np.where(W[1] == a, b, W[1]), W[2]


# ---------------------------------------------------------------- stroje
def shirt_front(t, sf, y0, y1, a0, vest=False):
    """gors koszuli z plisą i guzikami w wycięciu"""
    k = t.k
    t.patch(sf, [(-a0, y0), (-0.002, y1)], [(a0, y0), (0.002, y1)], 0.0012, SHIRT, F_FINE, nu=9, edge=0, lod=(1, 1, 1))


def tie(t, sf, y0, y1, slot=TIE, v=None):
    """krawat; v = (dół, góra, pół szerokości) wycięcia: szerszy koniec chowa się pod kamizelką albo klapami"""
    k = t.k
    ym = y0 - 0.0165 * k
    # węzeł: trapez wciśnięty w szczelinę kołnierzyka, pod nim zakładka i łezka
    u, v = np.linspace(-1, 1, 11), np.array([0, 0.03, 0.14, 0.32, 0.55, 0.78, 0.95, 1.0])
    yy = t.yneck + 0.0062 * k + (ym - t.yneck - 0.0062 * k) * v
    zt, zb = sf(0.0, t.yneck - 0.004 * k, 0.0)[2] + 0.0036, sf(0.0, ym, 0.0)[2] + 0.0040
    hw = np.interp(v, [0, 0.35, 1], [0.0128, 0.0112, 0.0060]) * k
    bz = np.interp(v, [0, 0.03, 0.2, 0.8, 0.97, 1.0], [0, 0.0030, 0.0062, 0.0056, 0.0034, 0.0])
    P = np.stack([hw[:, None] * u, yy[:, None] - 0.0020 * k * (1 - np.abs(u)) * (1 - v)[:, None] * 0 + 0 * u, (zt + (zb - zt) * v)[:, None] + bz[:, None] * np.sqrt(np.maximum(1 - u ** 4, 0)) - 0.0024 * np.abs(u) ** 3], -1)
    s = np.stack([P[..., 0], -P[..., 1]], -1)
    nn = grid_normals(P, False)
    t.tube(P, P[..., 0], slot, F_FINE, t.weights(P.reshape(-1, 3), 'szata'), ((1, 1), (2, 2), (4, 5)), uv=s, flip=nn[4, 5, 2] < 0, closed=False)
    for sg in (1, -1):  # dwie połówki pod węzłem dają zagłębienie pośrodku
        t.patch(sf, [(0.0 if sg > 0 else -0.0066 * k, ym + 0.004 * k), (0.0 if sg > 0 else -0.0092 * k, ym - 0.022 * k)], [(0.0066 * k if sg > 0 else 0.0, ym + 0.004 * k), (0.0092 * k if sg > 0 else 0.0, ym - 0.022 * k)], 0.0038, slot, F_FINE, nu=4, edge=0, lod=(1, 0, 0), curl=0.0016)
    y = np.linspace(ym + 0.004 * k, y1, 14)
    hw = np.interp(-y, [-(ym + 0.004 * k), -(ym - 0.05 * k), -(ym - 0.13 * k)], [0.0060 * k, 0.0135 * k, 0.0195 * k])
    if v is not None:
        hw = np.minimum(hw, v[2] * np.clip((y - v[0]) / (v[1] - v[0]), 0, 1) ** 0.9 + 0.0022)
    t.patch(sf, list(zip(-hw, y)), list(zip(hw, y)), 0.0036, slot, F_FINE, nu=5, edge=0.0016, lod=(1, 1, 1), curl=0.0016)


def collar(t, slot, fab, y0, h, fall, a0=0.10, gap=0.0014, spread=0.0, dip=0.005, back=0.008, off=0.0042, lay=0.40, nu=68, thick=0.0016, lod=((1, 1), (2, 3), (4, 6)), sh=1.0, rest=0.0):
    """wykładany kołnierz jednym kawałkiem: stójka, załamanie i wyłóg; fall(w) = długość wyłogu w odległości kątowej w od przodu"""
    from scipy.interpolate import CubicSpline
    from szata import body_sdf
    k = t.k
    if not hasattr(t, 'nk'):
        t.neck_probe()
    H0, C0, dC, yc, m = t.nk
    f = np.linspace(a0, TAU - a0, nu)
    # zagęszczenie przy rogach z przodu
    f = np.pi + (f - np.pi) * (1 - 0.25 * np.cos(np.clip(np.abs(f - np.pi) / (np.pi - a0), 0, 1) * np.pi / 2)) / 1.0
    f = a0 + (f - f[0]) / (f[-1] - f[0]) * (TAU - 2 * a0)
    P, _, _ = t.ring(H0[None] + gap, C0[None], np.array([yc]), 180)
    a, r = np.arctan2(P[0, :-1, 0], P[0, :-1, 2] - C0[1]), np.hypot(P[0, :-1, 0], P[0, :-1, 2] - C0[1])
    o = np.argsort(a); a, r = np.r_[a[o], a[o][0] + TAU], np.r_[r[o], r[o][0]]
    R = CubicSpline(a, r, bc_type='periodic')
    w = np.abs((f + np.pi) % TAU - np.pi)
    sgn = np.where(f < np.pi, 1, -1)
    yb = y0 - dip * k * gauss(w, 0.9) + back * k * (1 - np.cos(w)) / 2
    L = np.array([fall(x) for x in w]) * k
    rows = []
    def row(ang, y, rr):
        cz = C0[1] + (y - yc) * dC[1]
        rows.append(np.c_[np.sin(ang) * rr, y, cz + np.cos(ang) * rr])
    for s in (0.0, 0.5, 0.92):
        row(f, yb + h * k * s, R(f))
    row(f, yb + h * k + 0.0008, R(f) + 0.0012)
    row(f, yb + h * k + 0.0004, R(f) + 0.0030)
    for s in np.linspace(0.12, 1, 7):
        row(f + sgn * spread * gauss(w - a0, 0.42) * s, yb + h * k - L * s * np.sqrt(1 - lay ** 2), R(f) + 0.0036 + L * s * lay)
    Q = np.array(rows)
    sd = body_sdf(t, (t.G[:, [HAND_L, HAND_R]].sum(1) < 0.99) & (t.G[:, [HEAD, JAW, LID]].sum(1) < 0.99), 'cale')
    lo = np.linspace(0.0032, off, 7)[:, None] * np.ones(nu)
    Q[5:] = sd.wrap(Q[5:], lo, it=10, inside=True)
    if rest:  # rogi leżą na piersi, zamiast sterczeć
        Q[5:] = sd.wrap(Q[5:], lo, k=rest * smooth(1.15, 0.55, w)[None] * smooth(0.0, 0.55, np.linspace(0, 1, 7))[:, None], it=14)
    for _ in range(3):  # wygładzenie po dociśnięciu, bez ruszania brzegów
        Q[6:-1, 1:-1] = (Q[6:-1, 1:-1] * 2 + Q[5:-2, 1:-1] + Q[7:, 1:-1]) / 4
    N = grid_normals(Q, False)
    if (N[8] * (Q[8] - [0, 0, C0[1]]) * [1, 0, 1]).sum() < 0:
        N = -N
    e = Q[-1] - N[-1] * thick
    Q = np.r_[Q, e[None], (Q[-2] - N[-2] * thick)[None]]
    us = np.cumsum(np.c_[np.zeros(len(Q)), np.linalg.norm(np.diff(Q, axis=1), axis=2)], 1)
    vs = np.cumsum(np.r_[np.zeros((1, nu)), np.linalg.norm(np.diff(Q, axis=0), axis=2)], 0)
    n = grid_normals(Q, False)
    flip = (n[8] * (Q[8] - [0, 0, C0[1]]) * [1, 0, 1]).sum() < 0
    t.tube(Q, us, slot, fab, t.weights(Q.reshape(-1, 3), m), lod, uv=np.stack([us, -vs], 2), sh=sh, flip=flip, closed=False)


def shirt_collar(t, slot=SHIRT, dy=0.0, bow=False, op=0.0, fab=F_FINE, th=0.0, tip=None, edge=None, on=None, oh=0.0030):
    """kołnierzyk koszuli: niska stójka przy szyi, wyłóg opada na ramiona, rogi leżą płasko na piersi. op: rozpięcie pod szyją,
    edge = (powierzchnia koszuli, wycięcie): wyłóg wyrasta wprost z brzegu rozpiętej koszuli, jest z nią jednym kawałkiem"""
    from scipy.interpolate import PchipInterpolator
    from szata import body_sdf
    k = t.k
    if not hasattr(t, 'nk'):
        t.neck_probe()
    H0, C0, dC, yc, m = t.nk
    lin = onto(*t.linen[:2]); sf = edge[0] if edge and not th else t.linen[2]
    if on is not None:  # wierzch, na którym wyłóg leży na barkach i karku (koszula albo kamizelka)
        import trimesh
        top, on = trimesh.Trimesh(*on, process=False), onto(*on)
    R, _, _ = t.ring(H0[None] + 0.0016 + 0.35 * th, C0[None], np.array([yc]), 180)
    ra, rr = np.arctan2(R[0, :-1, 0], R[0, :-1, 2] - C0[1]), np.hypot(R[0, :-1, 0], R[0, :-1, 2] - C0[1])
    o = np.argsort(ra); ra, rr = ra[o], rr[o]
    a0 = 0.050 + (0.50 if tip else 0.62) * op
    if edge:
        F0 = edge[0](np.array([edge[1][2] * 0.97]), np.array([edge[1][1] - 0.0010 * k]), 0.0030)[0]
        a0 = float(np.arctan2(F0[0], F0[2] - C0[1]))
    nu = 61
    f = np.linspace(-1, 1, nu); f = np.sign(f) * np.abs(f) ** 0.82
    w = np.pi - np.abs(f) * (np.pi - a0); sg = np.where(f <= 0, 1, -1)  # 0 = przód, pi = kark
    y1 = t.yneck + dy + (0.0165 - (0.0112 + 0.0090 * op) * gauss(w - a0, 0.70) + 0.0070 * (1 - np.cos(w)) / 2) * k      # linia załamania: z przodu schodzi do węzła krawata

    def at(w, sg, y, dr):
        r_ = np.interp(sg * w, ra, rr, period=TAU) + dr
        return np.stack([np.sin(sg * w) * r_, y, C0[1] + (y - yc) * dC[1] + np.cos(w) * r_], -1)
    I = at(w, sg, y1, 0.0012 * np.ones(nu) + 0.0030 * op * gauss(w - a0, 0.4))
    qe = np.zeros(nu)
    if edge:  # przy samym rozcięciu stójka zanika, a linia załamania schodzi do brzegu koszuli
        qe = smooth(0.62, 0.0, w - a0)
        I = I * (1 - qe[:, None]) + (F0 * np.stack([sg, np.ones(nu), np.ones(nu)], 1)) * qe[:, None] + 0
        for _ in range(3):
            I[1:-1] = (I[1:-1] * 2 + I[:-2] + I[2:]) / 4
        y1 = I[:, 1].copy()
    # brzeg wyłogu: róg na piersi, dalej łukiem przez ramię na kark
    tip = tip or (0.0290 + 0.0035 * op, -(0.0215 if on is None else 0.0245) - 0.022 * op)  # rozpięty stoi przy szyi, a rogi idą w dół, pod klapy
    if bow:
        tip = (0.0235, -0.0150) if on is None else (0.0275, -0.0195)
    T0 = sf(np.array([tip[0] * k]), np.array([t.yneck + dy + tip[1] * k]), 0.0036)[0]
    ww = np.array([max(0.72, a0 + 0.24), 1.20, 1.70, 2.30, np.pi])
    yy = np.interp(ww, w[::-1][nu // 2:], y1[::-1][nu // 2:]) - np.array([0.0150, 0.0150, 0.0158, 0.0165, 0.0168]) * k
    E = np.r_[T0[None], at(ww, np.ones(5), yy, np.array([0.0070, 0.0062, 0.0050, 0.0044, 0.0042]) * k)]
    sd = body_sdf(t, (t.G[:, [HAND_L, HAND_R]].sum(1) < 0.99) & (t.G[:, [HEAD, JAW, LID]].sum(1) < 0.99), 'cale')
    for _ in range(3):  # brzeg wyłogu leży na ciele, na swojej wysokości
        y = E[1:, 1].copy()
        E[1:] = sd.wrap(E[1:], np.array([0.0070, 0.0062, 0.0052, 0.0046, 0.0046]) + th, it=12)
        E[1:, 1] = y
    if on is not None:  # brzeg leży na wierzchu: wysokość materiału tuż poza stójką
        def high(P):  # wysokość wierzchu pod punktami; -1 = nic tam nie ma
            o = P.reshape(-1, 3) * [1, 0, 1] + [0, 2.0, 0]
            l, i = top.ray.intersects_location(o, np.tile([0, -1.0, 0], (len(o), 1)))[:2]
            h = np.full(len(o), -1.0); np.maximum.at(h, i, l[:, 1])
            return h.reshape(P.shape[:-1])
        wt = np.arctan2(T0[0], T0[2] - C0[1] - (T0[1] - yc) * dC[1])  # kąt, pod którym leży róg
        dt = np.hypot(T0[0], T0[2] - C0[1] - (T0[1] - yc) * dC[1]) - np.interp(wt, ra, rr, period=TAU)
        wg, G = np.r_[ww[0], np.linspace(1.10, np.pi, 11)], []
        x1 = wg[4]
        for x in wg[4:]:  # bark i kark: od stójki na zewnątrz aż do materiału, gęsto dookoła szyi
            d = np.arange(0.0085, 0.036, 0.0010) * k
            X = at(np.full(len(d), x), np.ones(len(d)), np.full(len(d), np.interp(x, ww, yy)), d)
            h = high(X)
            j = min(int(np.argmax(h > 0)) + int(round(np.interp(x, [1.12, 1.35, 1.8, 2.4], [1, 4, 5, 4]))), len(d) - 1)
            o_ = oh + (0.0014 - oh) * smooth(1.65, 2.10, x)
            G.append(np.array([X[j, 0], h[j] + o_, X[j, 2]]) if h[j] > 0 else np.array([np.interp(x, ww, E[1:, c]) for c in range(3)]))
        G = np.array(G)
        for _ in range(3):
            G[1:-1] = (G[1:-1] * 2 + G[:-2] + G[2:]) / 4
        g1 = G[0]
        d1 = np.hypot(g1[0], g1[2] - C0[1] - (g1[1] - yc) * dC[1]) - np.interp(x1, ra, rr, period=TAU)
        s = (wg[:4] - a0) / (x1 - a0)  # od rogu do barku brzeg biegnie prosto, nad zagłębieniem obojczyka
        F_ = at(wt + (x1 - wt) * s, np.ones(4), T0[1] + (g1[1] - T0[1]) * s + 0.0006 * k * np.sin(np.pi * s), dt + (d1 - dt) * s)
        G = np.r_[on(F_, oh, push=1.0), G]
        E, ww = np.r_[E[:1], G], wg
        ow = oh + (0.0018 - oh) * smooth(1.65, 2.10, w)
    else:
        e = T0 * 0.55 + E[2] * 0.45 + [0.0015 * k, -0.0010 * k, 0]
        E[1] = lin(sd.wrap(e[None], 0.0062 + th), 0.0040, push=1.0)[0]
    O = PchipInterpolator(np.r_[a0, ww], E)(w) * np.stack([sg, np.ones(nu), np.ones(nu)], 1)
    v = np.array([0.0, 0.10, 0.25, 0.42, 0.60, 0.78, 0.93, 1.0])
    Q = I[None] * (1 - v[:, None, None]) + O[None] * v[:, None, None]
    rad = np.c_[np.sin(sg * w), np.zeros(nu), np.cos(w)]
    Q += (0.0024 * np.sin(np.pi * np.minimum(v * 1.6, 1)))[:, None, None] * rad[None]
    Q[1:] = sd.wrap(Q[1:], (0.0024 + th * 0.6 + 0.0018 * smooth(1.0, 0.5, w))[None] * np.ones((7, 1)), it=8, inside=True)
    for _ in range(2):
        Q[2:-1, 1:-1] = (Q[2:-1, 1:-1] * 2 + Q[1:-2, 1:-1] + Q[3:, 1:-1]) / 4
    for _ in range(3):  # nigdy pod materiałem koszuli
        Q[1:] = lin(Q[1:], 0.0032, push=smooth(1.15, 0.80, w)[None] * np.ones((7, 1)) if not th else smooth(0.1, 0.5, v[1:])[:, None] * np.ones(nu))
    if th:  # brzeg na grubym materiale: gładki łuk zamiast odbicia każdej fałdy, odsunięty tak, żeby nigdzie nie wszedł pod spód
        q = smooth(a0 + 0.10, a0 + 0.45, w)[None, 1:-1, None] * smooth(0.3, 0.7, v)[1:, None, None]
        for _ in range(2):
            for _ in range(14):
                Q[1:, 1:-1] += q * ((Q[1:, :-2] + Q[1:, 2:]) / 2 - Q[1:, 1:-1]) * 0.8
            Q[1:] = lin(Q[1:], 0.0036, push=(smooth(0.3, 0.7, v)[1:, None] * np.ones(nu)))
        for _ in range(5):
            Q[1:, 1:-1] += q * ((Q[1:, :-2] + Q[1:, 2:]) / 2 - Q[1:, 1:-1]) * 0.8
    if not th:  # brzeg i rogi: równa linia bez ząbków po dociskaniu do koszuli
        q = (smooth(a0 + 0.10, a0 + 0.55, w)[None, 1:-1] * smooth(0.15, 0.6, v)[1:, None])[..., None]
        if on is not None:  # od rogu po kark: prosto od załamania do brzegu, lekko wypukle
            u = smooth(0.40, 0.62, w)[None, :, None]
            B = I[None] * (1 - v[:, None, None]) + O[None] * v[:, None, None] + (np.array([0, .0022, .0034, .0036, .0030, .0018, .0006, 0]))[:, None, None] * (rad + [0, 0.7, 0])[None]
            Q = Q * (1 - u) + B * u
            q = q * smooth(1.0, 0.7, w)[None, 1:-1, None]  # dalej wyłóg jest gładki z konstrukcji, a wygładzanie ściągałoby go do szyi
        def lift(Q):  # z boku i z tyłu wyłóg leży na materiale, który przy szyi idzie pod górę
            h = high(Q[1:])
            Q[1:, :, 1] += np.maximum(h + 0.75 * ow - Q[1:, :, 1], 0) * smooth(0.95, 1.20, w) * (h > 0)
        for _ in range(3):
            for _ in range(10):
                Q[1:, 1:-1] += q * ((Q[1:, :-2] + Q[1:, 2:]) / 2 - Q[1:, 1:-1]) * 0.7
            if on is None:
                Q[1:] = lin(Q[1:], 0.0030, push=smooth(1.15, 0.80, w)[None] * np.ones((7, 1)))
            else:
                Q[1:] = lin(Q[1:], 0.0030, push=smooth(0.62, 0.45, w)[None] * np.ones((7, 1)))
                Q[2:] = on(Q[2:], 0.7 * oh, push=(smooth(0.42, 0.62, w) * smooth(1.25, 0.95, w))[None] * np.ones((6, 1)))
                lift(Q)
            Q[1:] = sd.wrap(Q[1:], np.full((7, nu), 0.0022), it=4, inside=True)
        for _ in range(4):
            Q[1:, 1:-1] += q * ((Q[1:, :-2] + Q[1:, 2:]) / 2 - Q[1:, 1:-1]) * 0.7
        if on is not None:
            lift(Q)
            Q[2:-1] = Q[2:-1] * 0.5 + (Q[1:-2] + Q[3:]) * 0.25
            lift(Q)
    n = grid_normals(Q, False)
    if (n[4] * rad).sum() < 0:
        n = -n
    dn = lambda d: np.outer(1 - 0.97 * qe, [0, -d * k, 0])
    st = [I - rad * 0.0016 + dn(0.0150), I - rad * 0.0018 + dn(0.0050), I - rad * 0.0012 + [0, 0.0002, 0]]
    e = Q[-1] - n[-1] * 0.0018
    Q = np.r_[np.array(st), Q, e[None], (Q[-2] - n[-2] * 0.0018)[None]]
    us = np.cumsum(np.c_[np.zeros(len(Q)), np.linalg.norm(np.diff(Q, axis=1), axis=2)], 1)
    us = np.repeat(us.mean(0)[None], len(Q), 0)
    vs = np.cumsum(np.r_[np.zeros((1, nu)), np.linalg.norm(np.diff(Q, axis=0), axis=2)], 0)
    n = grid_normals(Q, False)
    t.tube(Q, us, slot, fab, t.weights(Q.reshape(-1, 3), m), ((1, 1), (2, 2), (4, 6)), uv=np.stack([us, -vs], 2), flip=(n[7] * rad).sum() < 0, closed=False)
    if (n[7] * rad).sum() < 0:
        n = -n
    return Q[3:-2], n[3:-2]


def onto(P, T):
    """rzut punktów na gotową warstwę ubrania: f(Q, odstęp) -> punkt na materiale odsunięty wzdłuż normalnej"""
    import trimesh
    N, K = vnormals(P, T), cKDTree(P[T].mean(1))

    def f(Q, off, push=None):
        s = Q.shape
        X = Q.reshape(-1, 3)
        j = K.query(X, k=24)[1]
        c = trimesh.triangles.closest_point(P[T[j.ravel()]], np.repeat(X, 24, 0)).reshape(len(X), 24, 3)
        n = np.arange(len(X))
        w = np.linalg.norm(c - X[:, None], axis=2).argmin(1)
        c, i = c[n, w], j[n, w]
        b = np.clip(trimesh.triangles.points_to_barycentric(P[T[i]], c), 0, 1)
        n = (N[T[i]] * b[..., None]).sum(1)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        off = np.broadcast_to(off, s[:-1]).reshape(-1, 1)
        if push is not None:  # tylko wypycha to, co jest pod materiałem albo za blisko
            return (X + n * np.maximum(off - ((X - c) * n).sum(1, keepdims=True), 0) * np.broadcast_to(push, s[:-1]).reshape(-1, 1)).reshape(s)
        return (c + n * off).reshape(s)
    return f


def lapels(t, sf, yb, wide=1.0, peak=False, slot=TOP, a_top=0.036, off=0.0062):
    """klapy i kołnierz marynarki z jednej linii załamania: od guzika yb, przez obojczyk, dookoła karku. Wcięcie albo ostry czubek"""
    from scipy.interpolate import CubicSpline
    k = t.k
    if not hasattr(t, 'nk'):
        t.neck_probe()
    yt = t.yneck + 0.002 * k
    L, fg, wd = yt - yb, 0.80, 0.5 + 0.5 * wide
    inn = lambda f: a_top * k * np.maximum(f, 0) ** 0.9 + 0.001
    G0 = np.array([inn(fg), yb + L * fg])
    A = G0 + np.array([0.0235 * wd, -0.0050]) * k                                    # koniec szwu klapy z kołnierzem
    LP = A + np.array([0.0205, 0.0072] if peak else [0.0150, -0.0032]) * k * wd      # czubek klapy
    CP = A + np.array([0.0078, 0.0090] if peak else [0.0105, 0.0095]) * k * wd       # róg kołnierza
    q = np.linspace(0, 1, 11)
    ox = LP[0] * (1 - q) + 0.0045 * q + 0.0075 * k * wide * np.sin(np.pi * q) * (1 - q) ** 0.6
    oy = LP[1] * (1 - q) + (yb - 0.001) * q
    f = fg * (1 - q)
    for sg in (1, -1):
        t.patch(sf, [(sg * inn(x), yb + L * x) for x in f], list(zip(sg * ox, oy)), 0.0050, slot, nu=7, edge=0.0020, lod=(1, 1, 1), curl=0.0020)
    # kołnierz: linia załamania i brzeg jako krzywe w przestrzeni, między nimi materiał przyłożony do marynarki
    H0, C0, dC, yc, m = t.nk
    R, _, _ = t.ring(H0[None] + 0.0056, C0[None], np.array([yc]), 180)
    ra, rr = np.arctan2(R[0, :-1, 0], R[0, :-1, 2] - C0[1]), np.hypot(R[0, :-1, 0], R[0, :-1, 2] - C0[1])
    o = np.argsort(ra); ra, rr = ra[o], rr[o]
    y0 = t.yneck + 0.0125 * k

    def back(w, dr=0.0, dy=0.0):
        y = y0 + 0.0045 * k * (1 - np.cos(w)) / 2 + dy
        r = np.interp(w, ra, rr, period=TAU) + dr
        return np.stack([np.sin(w) * r, y * np.ones_like(w), C0[1] + (y - yc) * dC[1] + np.cos(w) * r], -1)

    def mirror(P):
        return np.r_[P, P[-2::-1] * [-1, 1, 1]]
    fr = np.array([fg, 0.87, 0.94])
    wb = np.array([1.12, 1.55, 2.0, 2.5, np.pi])
    I = mirror(np.r_[sf(inn(fr), yb + L * fr, 0.0068), back(wb)])
    W = 0.0235 * k * (0.7 + 0.3 * wide)
    rad = lambda w, d, h: back(np.array([w]), d * k, -h * k)[0]
    import trimesh
    gm = trimesh.Trimesh(*t.cloth, process=False)

    def hit(x, y, z):  # punkt marynarki trafiony promieniem: y=None z góry, z=None z przodu
        q = np.array([[x * k, 2.0 if y is None else t.yneck + y * k, 2.0 if z is None else z * k]])
        d = np.array([[0, -1.0, 0]]) if y is None else np.array([[0, 0, -1.0]])
        l = gm.ray.intersects_location(q, d)[0]
        return l[l[:, 1 if y is None else 2].argmax()]
    O = mirror(np.r_[sf(np.array([CP[0]]), np.array([CP[1]]), 0.004), [hit(0.0560, -0.0130, None), hit(0.0592, None, 0.0215), hit(0.0575, None, 0.0020), rad(2.02, 0.0140, 0.0200), rad(2.5, 0.0090, 0.0235), rad(np.pi, 0.0075, 0.0240)]])
    si = np.r_[0, np.cumsum(np.linalg.norm(np.diff(I, axis=0), axis=1))]; so = np.r_[0, np.cumsum(np.linalg.norm(np.diff(O, axis=0), axis=1))]
    nu, e = 47, 0.045
    u = np.r_[0, 0.004, np.linspace(0.02, 0.98, nu - 4), 0.996, 1]
    Pi = CubicSpline(si / si[-1], I)(u)
    Po = CubicSpline(so / so[-1], O)(np.clip((u - e) / (1 - 2 * e), 0, 1))
    A3 = sf(np.array([A[0]]), np.array([A[1]]), 0.004)[0]
    for x, s in ((np.clip(u / e, 0, 1), 1), (np.clip((1 - u) / e, 0, 1), -1)):
        z = x < 1
        Po[z] = (A3 * [s, 1, 1]) * (1 - x[z, None]) + Po[0 if s > 0 else -1] * x[z, None]
    v = np.array([0, 0.10, 0.24, 0.42, 0.62, 0.82, 0.955, 1.0])
    Q = Pi[None] * (1 - v[:, None, None]) + Po[None] * v[:, None, None]
    lay = onto(*t.cloth)
    hv = np.array([0.0068, 0.0076, 0.0078, 0.0070, 0.0058, 0.0046, 0.0034, 0.0004])[:, None] * np.ones(nu + 0)
    hv[:, [0, -1]] = 0.0004; hv[:, [1, -2]] = np.minimum(hv[:, [1, -2]], 0.0036)
    K = smooth(0.0, 0.42, v)[:, None, None] * np.ones((1, nu, 1))
    K[:, [0, 1, -2, -1]] = 1
    Q = Q * (1 - K) + lay(Q, hv) * K
    for _ in range(2):
        Q[2:-2, 2:-2] = (Q[2:-2, 2:-2] * 2 + Q[1:-3, 2:-2] + Q[3:-1, 2:-2]) / 4
    c = np.c_[Pi[:, 0], np.zeros(nu), Pi[:, 2] - C0[1]]; c /= np.linalg.norm(c, axis=1, keepdims=True)
    Q = np.r_[(Pi - c * 0.0024 - [0, 0.0105 * k, 0])[None], (Pi - c * 0.0016 - [0, 0.0016, 0])[None], Q]
    us = np.cumsum(np.c_[np.zeros(len(Q)), np.linalg.norm(np.diff(Q, axis=1), axis=2)], 1)
    us = np.repeat(us.mean(0)[None], len(Q), 0)
    vs = np.cumsum(np.r_[np.zeros((1, nu)), np.linalg.norm(np.diff(Q, axis=0), axis=2)], 0)
    n = grid_normals(Q, False)
    flip = n[5, nu // 2, 2] > 0
    t.tube(Q, us, slot, F_MAIN, t.weights(Q.reshape(-1, 3), 'szata'), ((1, 1), (2, 2), (3, 4)), uv=np.stack([us, -vs], 2), flip=flip, closed=False)


def pocket(t, sf, a, y, w, h, off=0.0032, slot=TOP, tilt=0.0):
    t.patch(sf, [(a - w / 2, y + h / 2), (a - w / 2, y - h / 2 - tilt)], [(a + w / 2, y + h / 2 + tilt), (a + w / 2, y - h / 2)], off, slot, nu=4, edge=0.0014, lod=(1, 0, 0), sh=0.95)


def upper(t, slot, fab, y_low, ease, thick, R=None, end=None, hull=None, skirt=None, pad=0.0, lv=1.05, lu=1.03, anc=(30, 6, 4), neck=(0.006, 0.012), seed=0, bend=5e-9, time=0.6, tuck=False, cuffpin=False, w0=None):
    """góra stroju z rękawami jednym kawałkiem. R: promienie rękawa (bark, ramię, łokieć, koniec), end: długość rękawa,
    hull: luz na obrysie tułowia (y) -> jedn., skirt: (y dołu, rozszerzenie(y), wiersze), anc: podkład (barki, rękawy, tułów)"""
    from szata import Szata, body_sdf
    k = t.k
    he, hd, ar = t.G[:, [HEAD, JAW, LID]].sum(1), t.G[:, [HAND_L, HAND_R]].sum(1), t.arm[0] + t.arm[1]
    yc = t.yhip + 0.030 * k if skirt else y_low
    g = Szata(t, ((he < 0.7) & (hd < 0.6) & (t.P[:, 1] > yc - 0.035) & (t.P[:, 1] < t.yneck + 0.045 * k)) | ((ar > 0.5) & (hd < 0.6)))
    g.cut(np.where(g.arm.max(1) > 0.45, 1, g.P[:, 1] - yc))
    zc = np.interp(0.0, [0, 1], [t.b.piv[NECK][2], 0])
    g.cut(t.yneck + (neck[0] + (neck[1] - neck[0]) * smooth(0.03, -0.03, g.P[:, 2] - zc)) * k - g.P[:, 1])
    end = g.arml[2] + 0.004 if end is None else end
    g.cut(np.where(g.arm.max(1) > 0.35, end - g.along, np.maximum(end - g.along, 0.004)))  # skraca rękaw, nie rusza boku tułowia pod pachą
    sd = body_sdf(t, (hd < 0.99) & (he < 0.99), 'cale')
    a = g.arm.max(1)
    g.taut(sd, ease + 0.0020 * smooth(0.02, 0.10, g.along) * smooth(0.3, 0.7, a), it=45)
    y = g.P[:, 1]
    fm = (lambda y: float(np.mean(skirt[1](y, np.linspace(0, TAU, 60))))) if skirt else (lambda y: 0.0)
    if hull:
        g.hull(lambda y: hull(y) + fm(max(y, t.ycrotch)), smooth(t.ysh - 0.035 * k, t.ysh - 0.085 * k, y) * (1 - smooth(0.2, 0.5, a)))
    if R:
        g.widen(np.interp(g.along, [0, g.arml[1] * 0.45, g.arml[1], min(end, g.arml[2])], R) * k, smooth(0.5, 0.95, a) * smooth(0.02, 0.09, g.along))
    if pad:  # wypełnienie barku: linia ramion prosta, rękaw wychodzi z niej pionowo
        n = g.N
        x = np.abs(g.P[:, 0])
        q = pad * k * gauss(g.along + 0.004, 0.024) * smooth(0.02, 0.5, a) * smooth(-0.3, 0.6, n[:, 1] + np.abs(n[:, 0]) * 0.5)
        g.P = g.P + np.c_[np.sign(g.P[:, 0]) * q * 0.70, pad * k * (0.62 * gauss(x - t.xsh - 0.004, 0.024) + 0.80 * gauss(x - 0.62 * t.xsh, 0.026)) * smooth(0.1, 0.7, n[:, 1]), 0 * q]
    if skirt:
        yh, fl, nr = skirt
        L = g.loop(yc)
        cx, cz = g.mid(np.array([yc]))
        g._hull = (*g._hull[:3], np.maximum.accumulate(g._hull[3] + 0, axis=0))
        ys = yc - (yc - yh) * np.linspace(0, 1, nr + 1)[1:]
        L0 = g.P[L]; th = np.arctan2(L0[:, 0] - cx, L0[:, 2] - cz); r0 = np.hypot(L0[:, 0] - cx, L0[:, 2] - cz)
        g.P[L, 1] = yc

        def shape(j, x, z):
            rr = np.maximum(r0, g.rho(th, np.full(len(th), max(ys[j], t.ycrotch + 0.002))) ) + fl(ys[j], th) - fm(max(ys[j], t.ycrotch + 0.002))
            return cx + np.sin(th) * rr, cz + np.cos(th) * rr

        g.skirt(L, ys, shape)
    g.chart(skirt[0] if skirt else yc, t.yneck - 0.002 * k)
    g.mark()
    y = g.P[:, 1]; a = g.arm.max(1)
    pin = np.zeros(len(y), bool)
    b = np.unique(g.border())
    pin[b[(y[b] > t.ysh) & (a[b] < 0.5)]] = True
    if tuck:
        pin[b[(a[b] < 0.4) & (y[b] < t.ysh - 0.1)]] = True
    if cuffpin:
        pin[b[a[b] > 0.5]] = True
    up = smooth(t.ysh - 0.05 * k, t.ysh + 0.005 * k, y) * (1 - smooth(0.05, 0.12, g.along) * (a > 0.5))
    A = anc[0] * up + (1 - up) * np.where(a > 0.5, anc[1], anc[2] if not skirt else anc[2] * smooth(t.yhip - 0.04, t.yhip + 0.06, y) + 0.4)
    if w0 is not None:
        A = A + w0(g)
    A = A + 45 * smooth(end - 0.016, end - 0.004, g.along) * (a > 0.5)  # brzeg rękawa trzyma okrągły kształt
    dn = 1 - up
    g.sim(sd, lu=1 + (lu - 1) * dn, lv=1 + (lv - 1) * dn * np.where(a > 0.5, 1.25, 1), thick=thick, pin=pin, anc=A, seed=seed, bend=bend, time=time)
    g.chart(y[y > -1].min(), t.yneck - 0.002 * k)
    t.g = g
    t.linen = g.P.copy(), g.T.copy(), g.sf
    return g


def under_panel(t, slot, fab, ease, yb, av, seed=0, v=None, op=False):
    """widoczny kawałek warstwy pod marynarką (gors koszuli, kamizelka): tylko to, co w wycięciu i trochę pod klapami"""
    from szata import Szata, body_sdf
    k = t.k
    he, ar = t.G[:, [HEAD, JAW, LID]].sum(1), t.arm[0] + t.arm[1]
    g = Szata(t, (he < 0.7) & (ar < 0.5) & (t.P[:, 1] > yb - 0.05 * k) & (t.P[:, 1] < t.yneck + 0.045 * k))
    g.cut(t.yneck + 0.007 * k - g.P[:, 1])
    sd = body_sdf(t, (t.G[:, [HAND_L, HAND_R]].sum(1) < 0.99) & (he < 0.99), 'cale')
    g.taut(sd, ease, it=40)
    g.hull(lambda y: ease, smooth(t.ysh - 0.02 * k, t.ysh - 0.07 * k, g.P[:, 1]))
    g.chart(yb - 0.03 * k, t.yneck + 0.001 * k); g.mark()
    s_, a = g.sf, g.arc(g.P)
    if slot == SHIRT:
        t.linen = g.P.copy(), g.T.copy(), s_
    front = np.where(g.P[:, 2] > np.interp(g.P[:, 1], g.ys[::-1], g.cz[::-1]), av * k - np.abs(a), -1)
    g.cut(np.minimum(front, g.P[:, 1] - (yb - 0.010 * k)))
    if v:
        cut_v(t, g, v)
        if op:
            t.linen = g.P.copy(), g.T.copy(), s_
    g.emit(slot, fab, (900, 260, 80), lip=0.0016 if v else 0, seam=False)
    return s_


def open_v(f, av):
    """rozpięta koszula: wąska szczelina, która ku górze rozchodzi się łagodnym esem"""
    f = np.clip(f, 0, 1)
    return av * (0.62 * f + 0.38 * f ** 2.4 + 0.075 * np.sin(TAU * f)) + 0.0006


def placket(t, sf, v, lod=(1, 1, 0)):
    """listwy rozpiętej koszuli: podwinięte brzegi po obu stronach rozcięcia, guziki zostają na prawej"""
    k = t.k
    yb, yv, av = v[:3]
    f = np.linspace(0, 1, 15)
    y, w = yb + (yv - yb) * f, open_v(f, av)
    for sg in (1, -1):
        in_, out = [(sg * (a - 0.0006), b) for a, b in zip(w, y)], [(sg * (a + 0.0072 * k), b) for a, b in zip(w, y)]
        t.patch(sf, in_[::-1], out[::-1], 0.0022, SHIRT, F_FINE, nu=5, nv=16, edge=0.0014, lod=lod, sh=0.97)
    for q in (0.22, 0.52, 0.80):
        t.button(sf, -(float(open_v(q, av)) + 0.0036 * k), yb + (yv - yb) * q, 0.0023, WHITE, off=0.0036)


def front_strip(t, sf, y0, y1):
    """zapięta część plisy pod rozpięciem"""
    k = t.k
    t.patch(sf, [(-0.0045 * k, y0 + 0.002), (-0.0045 * k, y1)], [(0.0045 * k, y0 + 0.002), (0.0045 * k, y1)], 0.0016, SHIRT, F_FINE, nu=4, nv=10, edge=0.0009, lod=(1, 1, 0), sh=0.97)
    for i in range(2):
        if y0 - (0.010 + 0.026 * i) * k > y1 + 0.004:
            t.button(sf, 0, y0 - (0.010 + 0.026 * i) * k, 0.0023, WHITE, off=0.0032)


def neck_clear(t, g, m=0.0060):
    """wierzchnie ubranie kończy się na zewnątrz stójki koszuli: nic nie wystaje między kołnierzem a szyją"""
    if not hasattr(t, 'nk'):
        t.neck_probe()
    H0, C0, dC, yc, _ = t.nk
    R, _, _ = t.ring(H0[None], C0[None], np.array([yc]), 180)
    ra, rr = np.arctan2(R[0, :-1, 0], R[0, :-1, 2] - C0[1]), np.hypot(R[0, :-1, 0], R[0, :-1, 2] - C0[1])
    o = np.argsort(ra)
    x, y, z = g.P[:, 0], g.P[:, 1], g.P[:, 2] - C0[1] - (g.P[:, 1] - yc) * dC[1]
    g.cut(np.where((y > t.yneck - 0.016 * t.k) & (g.arm.max(1) < 0.4), np.hypot(x, z) - np.interp(np.arctan2(x, z), ra[o], rr[o], period=TAU) - m, 0.05))


def cut_v(t, g, v):
    """wycięcie z przodu po gładkiej linii: v = (dół, góra, pół szerokości u góry[, rozpięta koszula])"""
    yb, yv, av = v[:3]
    a, y = g.arc(g.P), g.P[:, 1]
    f = (y - yb) / (yv - yb)
    inn = np.where(f > 0, open_v(f, av) if len(v) > 3 else av * np.maximum(f, 0) ** 0.9 + 0.001, 0.001 + f * 0.25)
    g.cut(np.where((g.P[:, 2] > np.interp(y, g.ys[::-1], g.cz[::-1])) & (g.arm.max(1) < 0.4), np.abs(a) - inn, 0.05))


def jacket(t, y_hem, ease=0.0105, waist=-0.004, pad=0.006, slot=TOP, seed=0, buttons=2, yb=None, hem_cut=0.016, flare=0.010, nrow=40, lap=1.0, peak=False, dbl=False, y_cuff=None, v=True, fab=F_MAIN):
    """marynarka, płaszcz, tunika: krojona na obrysie, usztywniona na piersi i barkach, luźna w rękawach i połach"""
    k = t.k
    yw = t.yhip + 0.115 * k
    if yb is None:
        yb = yw + 0.012 * k
    th = 0.0045 + 0.30 * ease  # im grubszy strój, tym więcej warstw pod spodem
    e = lambda y: 0.0052 + 0.50 * ease + waist * gauss(y - yw, 0.05 * k)
    long = y_hem < t.ycrotch - 0.08
    fl = lambda y, a: flare * smooth(yw - 0.02, max(y_hem, t.ycrotch - 0.05), y) + (0.0055 * smooth(t.yhip, y_hem, y) * np.cos(5 * a + 0.7 * np.sin(2 * a)) if long else 0)
    wy = t.b.piv[HAND_L][1]
    from szata import Szata
    arml = np.linalg.norm(t.b.piv[ARM_L] - t.b.piv[FORE_L]) + np.linalg.norm(t.b.piv[FORE_L] - t.b.piv[HAND_L])
    end = arml - ((y_cuff if y_cuff is not None else wy + 0.006) - wy)
    w = 0.6 * ease
    keep = lambda g: 40 * gauss(g.P[:, 1] - yb, 0.012) * gauss(g.P[:, 0], 0.012) * (g.P[:, 2] > 0)
    g = upper(t, slot, fab, None, th * 0.95, th, R=(0.0285 + w, 0.0268 + w, 0.0230 + w, 0.0188 + w), end=end, hull=e, skirt=(y_hem, fl, max(6, int((t.yhip + 0.03 * k - y_hem) / 0.0085))), pad=pad, lv=1.022, lu=1.008,
              anc=(60, 7, 16), neck=(0.004, 0.013), seed=seed, bend=2.5e-9, time=0.6 if not long else 0.8, w0=keep)
    sf = g.sf
    if hem_cut:  # poły zaokrąglone z przodu
        a = g.arc(g.P)
        g.cut(np.where((g.P[:, 2] > 0) & (g.arm.max(1) < 0.4), g.P[:, 1] - (y_hem + hem_cut * gauss(a, 0.017 * k)), 1))
    if v:
        cut_v(t, g, (yb, t.yneck + 0.002 * k, 0.036 * k))
    t.cloth = g.P.copy(), g.T.copy()
    if v:
        neck_clear(t, g)
    g.emit(slot, fab, (7800, 1400, 290), lip=0.0030)
    if v:
        lapels(t, sf, yb, wide=lap, peak=peak, slot=slot)
    # krawędź zapięcia: cień szczeliny i zakładka
    ax = 0.030 * k if dbl else 0.0055
    lo = y_hem + hem_cut + 0.004
    t.patch(sf, [(-0.002, yb + 0.002), (-0.002, lo)], [(ax, yb + 0.002), (ax, lo)], 0.0018, slot, nu=4, nv=26, edge=0.0010, lod=(1, 1, 0))
    for i in range(buttons):
        y = yb - 0.004 - i * 0.046 * k
        for a in ((0.026 * k, -0.030 * k) if dbl else (0.0012,)):
            t.button(sf, a, y, off=0.0045)
    return sf, yb


def bowtie(t, sf, y):
    """muszka wiązana ręcznie: skrzydła wąskie przy węźle i szerokie na końcach, promieniste fałdki, druga warstwa z tyłu, owinięty węzeł"""
    k = t.k
    yc = t.yneck - 0.0030 * k
    z0 = float(sf(0.0, t.yneck - 0.006 * k, 0.0)[2]) + 0.0068
    bend = lambda x: -7.5 / k * x ** 2                      # skrzydła idą łukiem za kołnierzykiem
    W = lambda P: t.weights(P.reshape(-1, 3), 'szata')

    def wing(sg, L, h1, dy, dz, tilt, puff, lod, sh=1.0):
        u, v = np.linspace(0, 1, 13), np.linspace(-1, 1, 11)
        U, V = np.meshgrid(u, v, indexing='ij')
        h = (0.0036 + (h1 - 0.0036) * smooth(0.02, 0.86, U) ** 0.9) * k
        x = 0.0024 * k + L * k * U * (1 - 0.050 * smooth(0.6, 1.0, U) * (1 - np.abs(V)) * 1.4)     # końce lekko wklęsłe
        fold = np.cos(V * 5.2 + 0.5 * sg) * (1 - U) ** 1.3 * 0.0011 + np.cos(V * 2.4 + 0.8) * 0.0005 * (1 - U)
        body = puff * np.sqrt(np.maximum(1 - V ** 4, 0)) * np.sin(np.pi * np.clip(0.18 + 0.80 * U, 0, 1)) ** 0.8
        fr = np.stack([sg * x, yc + dy * k + V * h + tilt * x, z0 + dz + bend(x) + body + fold], -1)
        bk = fr.copy(); bk[..., 2] = z0 + dz + bend(x) - 0.0007
        for g_, front in ((fr, 1), (bk, 0)):
            n = grid_normals(g_, False)
            fl = (n[..., 2].sum() < 0) if front else (n[..., 2].sum() > 0)
            t.tube(g_, g_[..., 0], TIE, F_FINE, W(g_), lod if front else (lod[0], None, None), uv=np.stack([g_[..., 0], -g_[..., 1]], 2), sh=sh, flip=fl, closed=False)
        rim = np.concatenate([np.stack([fr[:, 0], bk[:, 0]]), np.stack([fr[-1], bk[-1]])[:, 1:], np.stack([fr[::-1, -1], bk[::-1, -1]])[:, 1:]], 1)
        c = fr[6, 5]
        n = grid_normals(rim, False)
        t.tube(rim, rim[..., 0], TIE, F_FINE, W(rim), (lod[0], None, None), sh=sh * 0.9, flip=(n * (rim - c)).sum() < 0, closed=False)
    for sg in (1, -1):
        wing(sg, 0.0262, 0.0098, -0.0004, -0.0024, -0.030 * sg, 0.0008, ((2, 2), None, None), sh=0.80)
        wing(sg, 0.0245, 0.0118, 0.0, 0.0, 0.018 * sg, 0.0030, ((1, 1), (2, 2), (4, 5)))
    # węzeł: krótki pasek zawinięty pośrodku
    a, q = np.linspace(-1, 1, 11), np.linspace(-1, 1, 7)
    A, Q = np.meshgrid(a, q, indexing='ij')
    hw = (0.0043 + 0.0007 * Q ** 2) * k
    P = np.stack([A * hw, yc + Q * 0.0058 * k * (1 - 0.10 * A ** 2), z0 - 0.0012 + 0.0062 * np.sqrt(np.maximum(1 - A ** 4, 0)) * (1 - 0.32 * Q ** 4) + 0.0003 * np.cos(Q * 6)], -1)
    n = grid_normals(P, False)
    t.tube(P, P[..., 0], TIE, F_FINE, W(P), ((1, 1), (2, 2), (5, 6)), uv=np.stack([P[..., 0], -P[..., 1]], 2), flip=n[..., 2].sum() < 0, closed=False)


def spats(t):
    """białe getry na butach"""
    for side in (0, 1):
        m = (t.G[:, [(FOOT_L, FOOT_R)[side], (SHIN_L, SHIN_R)[side]]].sum(1) > 0.5) & (t.P[:, 1] < 0.12 * t.k)
        ys = np.linspace(0.060, 0.022, 7) * t.k
        H, C = t.support(m & (t.P[:, 2] < 0.052), ys, nth=48, harm=7, sy=0)
        P, s, _ = t.ring(H + 0.0050, C, ys, 20)
        t.tube(P, s, WHITE, F_FINE, t.bone(P, (FOOT_L, FOOT_R)[side]), ((1, 1), (2, 2), None))


def suit(t, seed=0, dbl=False, three=False, square=True, bow=False, spat=False, op=False):
    k = t.k
    t.shoes(); t.trousers()
    if spat:
        spats(t)
    yb = t.yhip + 0.127 * k
    top = t.yneck + 0.006 * k
    vo = (t.yneck - 0.080 * k, t.yneck + 0.0066 * k, 0.0215 * k, 1)
    ss = under_panel(t, SHIRT, F_FINE, 0.0030, yb, 0.052, v=vo if op else None, op=op)
    if three:  # kamizelka widoczna w wycięciu
        yv = yb + 0.052 * k
        sv = under_panel(t, TOP2, F_MAIN, 0.0050, yb, 0.056, v=(yv, t.yneck, 0.038 * k))
        for i in range(2):
            t.button(sv, 0.0008, yv - 0.010 * k - i * 0.024 * k, 0.0031, off=0.0026)
    if bow:
        bowtie(t, ss, top - 0.012 * k)
    elif not op:
        tie(t, ss, top - 0.002, yb + (0.050 if three else 0.002) * k, v=(yv, t.yneck, 0.038 * k) if three else (yb, t.yneck + 0.002 * k, 0.036 * k))
    if op != 'nad':
        shirt_collar(t, bow=bow, op=0.75 * bool(op), edge=(ss, vo) if op else None)
    if op:
        placket(t, ss, vo)
        front_strip(t, ss, vo[0], yb)
    sf, yb = jacket(t, t.yhip - 0.062 * k, seed=seed, buttons=2 if not dbl else 3, dbl=dbl, peak=dbl)
    if op == 'nad':  # duży kołnierz wyłożony na klapy marynarki
        t.linen = (*t.cloth, sf)
        shirt_collar(t, fab=F_PLAIN, op=0.80, th=0.0060, tip=(0.0470, -0.0330), edge=(ss, vo))
    for sg in (1, -1):
        pocket(t, sf, sg * 0.062 * k, t.yhip + 0.030 * k, 0.050 * k, 0.017 * k)
        t.cuff(0 if sg > 0 else 1, t.b.piv[HAND_L][1] + 0.016, t.b.piv[HAND_L][1] - 0.003, 0.0052, SHIRT, F_FINE)
    pocket(t, sf, 0.064 * k, t.ysh - 0.060 * k, 0.034 * k, 0.0085 * k, off=0.0026, tilt=0.002)
    if square and not op:
        t.patch(sf, [(0.053 * k, t.ysh - 0.044 * k), (0.053 * k, t.ysh - 0.056 * k)], [(0.066 * k, t.ysh - 0.040 * k), (0.072 * k, t.ysh - 0.056 * k)], 0.0022, TIE if square == 'tie' else SHIRT, F_FINE, nu=4, edge=0.001, lod=(1, 0, 0))
    return dict(neck=t.yneck + 0.006 * k, hands=t.b.piv[HAND_L][1] + 0.012, open=0.092 * k if op else 0)


# ---- wspólne kawałki
def belt(t, sf, y, h=0.0085, slot=BLACK, buckle=True, off=0.0042, fab=F_LEATHER):
    """pas na obrysie tułowia: pierścień trochę większy od ubrania pod spodem"""
    a = np.linspace(-1, 1, 49)
    per = 2 * sf_len(t, y)
    P = np.array([sf(a * per / 2, np.full(49, y + d), np.full(49, o)) for d, o in ((h, 0.0004), (h * 0.8, off), (-h * 0.8, off), (-h, 0.0004))])
    P[:, -1] = P[:, 0]
    s = np.repeat((a * per / 2)[None], 4, 0)
    t.tube(P, s, slot, fab, t.weights(P.reshape(-1, 3), 'szata'), ((1, 1), (1, 2), (3, 4)), uv=np.stack([s, P[..., 1]], 2))
    if buckle:
        w, g = 0.011 * t.k, h * 1.15
        t.patch(sf, [(-w, y + g), (-w, y - g)], [(w, y + g), (w, y - g)], off + 0.0022, METAL, F_METAL, nu=4, edge=0.002, lod=(1, 1, 0))


def sf_len(t, y):
    return float(np.interp(y, t._ly, t._ll))


def remember(t, P, s):
    y = P[:, P.shape[1] // 2, 1]
    o = np.argsort(y)
    t._ly, t._ll = y[o], ((s.max(1) - s.min(1)) / 2)[o]


def blouse(t, slot, fab=F_FINE, sleeves='long', seed=0, y_low=None, ease=0.0030, full=1.0, tuck=True, sl=None, lods=(7600, 1300, 270), hull=0.0050, neck=(0.004, 0.012), keep=None, lv=1.055):
    """koszula, bluzka: sleeves long / rolled / short; full: pełność rękawa; keep(g): pole zostawianego materiału (reszta leży pod inną warstwą)"""
    k = t.k
    p = t.b.piv
    arm, fore = np.linalg.norm(p[ARM_L] - p[FORE_L]), np.linalg.norm(p[FORE_L] - p[HAND_L])
    wy = p[HAND_L][1]
    r = lambda *a: tuple(0.026 + (x - 0.026) * full if x > 0.026 else x for x in a)
    if sleeves == 'long':
        end, R = arm + fore - 0.012, r(0.0330, 0.0322, 0.0290, 0.0250)
    elif sleeves == 'rolled':
        end, R = arm + 0.030 * k, r(0.0330, 0.0322, 0.0295, 0.0280)
    else:
        end, R = sl or 0.085 * k, r(0.0345, 0.0370, 0.0370, 0.0370)
    y_low = t.yhip + 0.095 * k if y_low is None else y_low
    g = upper(t, slot, fab, y_low, ease, 0.0020, R=R, end=end, hull=lambda y: hull, lv=lv, lu=1.035, anc=(30, 3, 3), neck=neck, seed=seed, bend=5e-9, tuck=tuck, cuffpin=False)
    t.linen = g.P.copy(), g.T.copy(), g.sf
    if keep:
        g.cut(keep(g))
    g.emit(slot, fab, lods, lip=0.0018)
    if sleeves == 'long':  # mankiet, nad którym zbiera się materiał
        for side in (0, 1):
            t.cuff(side, wy + 0.018, wy - 0.001, 0.0056, slot, fab, lod=((1, 1), (1, 2), None))
        return g, wy + 0.004
    if sleeves == 'rolled':
        ye = p[FORE_L][1] - 0.030 * k
        for side in (0, 1):
            t.cuff(side, ye + 0.010, ye - 0.004, 0.0100, slot, fab)
        return g, ye - 0.004
    return g, None


def strap(t, keys, w, off, slot, fab=F_MAIN, n=34, lod=((1, 1), (2, 2), (4, 4))):
    """taśma przez ramię: keys = kolejne punkty w przestrzeni (przód, bark, plecy), przyłożona do ubrania t.linen; w: pół szerokości"""
    from scipy.interpolate import CubicSpline
    K = np.array(keys, float)
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(K, axis=0), axis=1))]
    P = CubicSpline(s / s[-1], K)(np.linspace(0, 1, n))
    lay = onto(*t.linen[:2])
    for _ in range(3):
        P = lay(P, 0.0)
        P[1:-1] = (P[:-2] + P[1:-1] * 2 + P[2:]) / 4
    A, B = lay(P, 0.0), lay(P, 1.0)
    N = B - A; N[1:-1] = (N[:-2] + N[1:-1] + N[2:]) / 3; N /= np.linalg.norm(N, axis=1, keepdims=True)
    T = np.gradient(P, axis=0)
    U = np.cross(T, N); U /= np.linalg.norm(U, axis=1, keepdims=True)
    P = lay(P, 0.0, push=1.0)
    R = np.stack([P + U * x * w + N * (off + h) for x, h in ((-1, -off), (-0.94, 0), (0, 0.0006), (0.94, 0), (1, -off))], 1)
    us = np.tile(np.array([-1, -0.94, 0, 0.94, 1]) * w, (n, 1)); vs = np.tile(np.linspace(0, s[-1], n)[:, None], (1, 5))
    m = grid_normals(R, False)
    t.tube(R, us, slot, fab, t.weights(R.reshape(-1, 3), 'szata'), lod, uv=np.stack([us, -vs], 2), flip=(m[:, 2] * N).sum() < 0, closed=False)


def over(t, sg, xf, yf, xs, xb, yb, k):
    """tor szelki: od (xf, yf) z przodu, przez bark w odległości xs od szyi, do (xb, yb) na plecach"""
    import trimesh
    m = trimesh.Trimesh(*t.linen[:2], process=False)

    def hit(o, d, ax, hi):
        l = m.ray.intersects_location(np.array([o], float), np.array([d], float))[0]
        return l[(l[:, ax] * hi).argmax()]
    f = lambda q: hit([sg * (xf + (xs - xf) * q) * k, yf + (t.yneck - 0.006 * k - yf) * q, 2], [0, 0, -1], 2, 1)
    b = lambda q: hit([sg * (xs + (xb - xs) * q) * k, t.yneck - 0.006 * k + (yb - t.yneck + 0.006 * k) * q, -2], [0, 0, 1], 2, -1)
    return [f(0), f(0.35), f(0.7), f(0.92), hit([sg * xs * k, 2, t.b.piv[NECK][2]], [0, -1, 0], 1, 1), b(0.12), b(0.4), b(0.7), b(1.0)]


def braces(t, sf, y0, y1, slot=TOP2):
    k = t.k
    for sg in (1, -1):
        strap(t, over(t, sg, 0.043, y1, 0.047, 0.016, y1, k), 0.0050 * k, 0.0022, slot, F_PLAIN)


def vest(t, seed=0, sleeves='long', tied=True, watch=True, bow=False):
    from szata import Szata
    k = t.k
    t.shoes(); t.trousers()
    yw = t.yhip + 0.115 * k
    yb, top = t.ysh - 0.055 * k, t.yneck + 0.004 * k

    yc, xc = t.ysh - 0.018 * k, t.xsh + 0.012 * k  # wycięcie na rękaw: gładki owal, który u góry przechodzi przez całe ramię
    op = not tied and not bow  # bez krawata: rozpięty pod szyją
    vo = (t.yneck - 0.050 * k, t.yneck + 0.0038 * k, 0.0185 * k, 1)
    hole = lambda P: np.hypot(np.minimum(np.abs(P[:, 0]) - xc, 0) / (0.0335 * k), (P[:, 1] - yc) / np.where(P[:, 1] > yc, 0.080 * k, 0.046 * k))

    def hide(g):  # koszula zostaje tylko tam, gdzie ją widać: rękawy z barkiem i wycięcie kamizelki
        x, y = np.abs(g.P[:, 0]), g.P[:, 1]
        arm = 0.030 * (1.10 - hole(g.P))
        v = np.clip((y - yb) / (t.yneck + 0.002 * k - yb), 0, 1)  # wycięcie kamizelki z zakładką 1 cm
        front = np.where(g.P[:, 2] > 0, np.minimum((0.008 + 0.027 * v ** 0.8) * k - np.abs(g.arc(g.P)), y - (yb - 0.004 * k)), -0.02)
        szyja = np.where((g.P[:, 2] > 0) & (np.abs(g.arc(g.P)) < 0.030 * k), y - (t.yneck - 0.004 * k), -0.02)  # dalej wszystko zakrywa wyłóg kołnierzyka
        return np.where(g.arm.max(1) > 0.5, 0.02, np.maximum(np.maximum(arm, front), szyja))

    def press(g):  # pod kamizelką koszula leży płasko na ciele
        from szata import body_sdf
        q = smooth(0.72, 0.96, hole(g.P)) * (g.arm.max(1) < 0.6)
        g.P = body_sdf(t, None, 'cale').wrap(g.P, 0.0012, q)
        if op:
            cut_v(t, g, vo)
        return hide(g)
    g, hands = blouse(t, SHIRT, sleeves=sleeves, seed=seed, y_low=yw - 0.050 * k, keep=press)
    ss = g.sf
    if bow:
        bowtie(t, ss, top - 0.012 * k)
    elif tied:
        tie(t, ss, top - 0.002, yb + 0.002 * k, v=(yb, t.yneck + 0.002 * k, 0.036 * k))
    if op:
        placket(t, ss, vo)
        front_strip(t, ss, vo[0], yb)
    koszula = t.linen
    g = upper(t, TOP, F_MAIN, yw - 0.062 * k, 0.0052, 0.0050, hull=lambda y: 0.0062 + 0.003 * smooth(yw, yw - 0.04, y), lv=1.0, lu=1.0, anc=(60, 60, 30), neck=(0.002, 0.009), seed=seed, bend=3e-9, time=0.35, end=0.05)
    sf = g.sf
    kamizelka, t.linen = t.linen[:2], koszula
    shirt_collar(t, bow=bow, op=0.6 * op, edge=(ss, vo) if op else None, on=kamizelka)
    g.cut(np.where(g.P[:, 1] > t.ysh - 0.10 * k, hole(g.P) - 1, 1)).island()
    a = np.abs(g.arc(g.P))
    front = g.P[:, 2] > np.interp(g.P[:, 1], g.ys[::-1], g.cz[::-1])
    g.cut(g.P[:, 1] - yw - k * np.where(front, np.interp(a, [0, 0.022 * k, 0.062 * k], [-0.038, -0.054, -0.030]), -0.030))  # dwa szpice z przodu
    cut_v(t, g, (yb, t.yneck + 0.002 * k, 0.036 * k))
    neck_clear(t, g)
    g.emit(TOP, F_MAIN, (4200, 800, 170), lip=0.0032, seam=False)
    for sg in (1, -1):  # obszycie wycięcia
        pocket(t, sf, sg * 0.045 * k, yw + 0.030 * k, 0.034 * k, 0.0075 * k, off=0.0026, tilt=0.003)
    t.patch(sf, [(-0.002, yb + 0.001), (-0.002, yw - 0.022 * k)], [(0.0055, yb + 0.001), (0.0055, yw - 0.022 * k)], 0.0018, TOP, nu=4, nv=16, edge=0.0010, lod=(1, 1, 0))
    for i in range(5):
        t.button(sf, 0.0018, yb - 0.008 * k - i * 0.0205 * k, 0.0033, off=0.0042)
    if watch:  # dewizka
        a = np.linspace(0, 1, 12)
        t.patch(sf, [(0.002 + 0.043 * k * x, yw + 0.034 * k - 0.016 * k * np.sin(np.pi * x)) for x in a], [(0.002 + 0.043 * k * x, yw + 0.0315 * k - 0.016 * k * np.sin(np.pi * x)) for x in a], 0.0045, METAL, F_METAL, nu=2, edge=0, lod=(1, 0, 0))
    return dict(neck=top, hands=hands, open=0.062 * k if op else 0)


def shirt(t, seed=0, sleeves='rolled', sus=True, kerchief=False, overalls=False, op=False):
    k = t.k
    t.shoes(); t.trousers()
    yw = t.yhip + 0.100 * k
    top = t.yneck + 0.004 * k
    g, hands = blouse(t, TOP, sleeves=sleeves, seed=seed, y_low=yw - 0.010 * k, full=1.05, hull=0.0075, lv=1.07,
                      keep=(lambda g: (cut_v(t, g, (t.yneck - 0.044 * k, t.yneck + 0.003 * k, 0.020 * k, 1)), np.ones(len(g.P)))[1]) if op else None)
    sf = g.sf
    yp = t.yneck - (0.046 if op else 0.008) * k
    t.patch(sf, [(-0.0045, yp), (-0.0045, yw)], [(0.0045, yp), (0.0045, yw)], 0.0014, TOP, F_FINE, nu=4, nv=30, edge=0.0008, lod=(1, 1, 0), sh=0.96)
    for i in range(op, 2 if overalls else 6):
        t.button(sf, 0, t.yneck - 0.024 * k - i * 0.030 * k, 0.0025, SHIRT, off=0.0028)
    if sus:
        braces(t, sf, t.yneck - 0.006 * k, yw)
    shirt_collar(t, slot=TOP, op=0.6 * op, edge=(sf, (t.yneck - 0.044 * k, t.yneck + 0.003 * k, 0.020 * k, 1)) if op else None, on=t.linen[:2], oh=0.0062 if sus else 0.0030)
    if kerchief:  # chustka na szyi
        t.neck_ring(top + 0.012 * k, top - 0.006 * k, 0.0050, 0.0105, 0, TAU, TIE, F_FINE, nu=33, nv=5, roll=0.004, back=0.005 * k, points=0.0)
        t.patch(sf, [(-0.0060, top - 0.002), (-0.0150, top - 0.026 * k), (-0.0040, top - 0.044 * k)], [(0.0060, top - 0.002), (0.0110, top - 0.022 * k), (-0.0010, top - 0.044 * k)], 0.0060, TIE, F_FINE, nu=5, edge=0.0014, lod=(1, 1, 0), curl=0.002)
    if overalls:  # ogrodniczki: wysoki karczek z kieszeniami, plecy i szelki z klamrami
        yb, y1 = t.ysh - 0.034 * k, yw - 0.017 * k  # zachodzi na spodnie
        hf = lambda y: sf_len(t, y)
        y = np.linspace(yb, y1, 9); q = np.linspace(0, 1, 9)
        wf = 0.0415 * k * (1 - q) + 0.092 * k * smooth(0.10, 1.0, q) ** 1.1 + 0.012 * k * q
        Bp, Bn = t.patch(sf, list(zip(-wf, y)), list(zip(wf, y)), 0.0060, PANTS, F_MAIN, nu=13, edge=0.0014, lod=(1, 1, 1), sm=12, off2=0.0010)
        from scipy.ndimage import map_coordinates
        my = Bp[:, Bp.shape[1] // 2, 1]; mx = Bp[..., 0]
        ry = np.r_[-0.0220, -0.0230, np.linspace(-0.0232, -0.0600, 8), -0.0610] * k + yb
        rx = np.r_[-0.0262, -0.0254, np.linspace(-0.0250, 0.0250, 9), 0.0254, 0.0262] * k
        ii = np.interp(-ry, -my, np.arange(len(my)))[:, None] * np.ones(len(rx))
        jj = np.array([[np.interp(x, mx[int(round(i))], np.arange(mx.shape[1])) for x in rx] for i in ii[:, 0]])
        at = lambda A: np.stack([map_coordinates(A[..., c], [ii, jj], order=1, mode='nearest') for c in range(3)], -1)
        h = np.full(ii.shape, 0.0021); h[0] = h[-1] = 0; h[:, 0] = h[:, -1] = 0; h[2:-2, 6] = 0.0009  # przeszycie: przegródka na ołówek
        K = at(Bp) + at(Bn) * h[..., None]
        n = grid_normals(K, False)
        t.tube(K, K[..., 0], PANTS, F_MAIN, t.weights(K.reshape(-1, 3), 'szata'), ((1, 1), (2, 3), None), uv=np.stack([K[..., 0], -K[..., 1]], 2), sh=0.95, flip=(n * at(Bn)).sum() < 0, closed=False)
        yt = t.ysh - 0.060 * k
        z = np.linspace(yt, y1, 7); q = np.linspace(0, 1, 7); wb = 0.030 * k + 0.060 * k * smooth(0.0, 1.0, q)
        for sg in (1, -1):
            h = np.array([hf(v) for v in z])
            t.patch(sf, list(zip(sg * (h + 0.0004), z)), list(zip(sg * (h - wb), z)), 0.0044, PANTS, F_MAIN, nu=7, edge=0, lod=(1, 1, 1), sm=10, off2=0.0010)
            strap(t, over(t, sg, 0.033, yb - 0.012 * k, 0.050, 0.012, yt - 0.004 * k, k), 0.0078 * k, 0.0050, PANTS, F_MAIN)
            t.button(sf, sg * 0.033 * k, yb - 0.008 * k, 0.0044, METAL, F_METAL, off=0.0074)
    if overalls:
        belt(t, sf, yw - 0.007 * k, 0.0105 * k, PANTS, False, 0.0078, F_MAIN)  # wszyty pas zakrywa szew ze spodniami
    else:
        belt(t, sf, yw - 0.001)
    return dict(neck=top, hands=hands, open=0.052 * k if op else 0)


def coat(t, seed=0, tied=True, belted=False, collar='lapel', shabby=False):
    """płaszcz do pół łydki, dwurzędowy"""
    k = t.k
    t.shoes(); t.trousers()
    kn = t.b.piv[SHIN_L][1]
    y_hem = kn - 0.045 * k
    v = collar == 'lapel'
    top = t.yneck + 0.006 * k
    if v:
        y0 = t.yhip + 0.127 * k
        ss = under_panel(t, SHIRT, F_FINE, 0.0030, y0, 0.052)
        if tied:
            tie(t, ss, top - 0.002, y0 + 0.004 * k, v=(y0, t.yneck + 0.002 * k, 0.036 * k))
        if not shabby:
            shirt_collar(t)
        else:  # szalik zamiast kołnierzyka
            t.neck_ring(top + 0.016 * k, top - 0.010 * k, 0.0060, 0.0130, 0, TAU, SHIRT, F_PLAIN, nu=33, nv=6, roll=0.006, back=0.004 * k)
    else:  # kurtka marynarska / szata: stójka
        t.neck_ring(top - 0.004 * k, top + 0.016 * k, 0.0060, 0.0072, 0.10, TAU - 0.10, TOP2, F_MAIN, nu=33, nv=4, back=0.007 * k, dip=0.004 * k)
    sf, yb = jacket(t, y_hem, ease=0.0165, waist=-0.003, pad=0.010, seed=seed, buttons=3, dbl=True, hem_cut=0, flare=0.013, lap=1.35, y_cuff=t.b.piv[HAND_L][1] - 0.002, v=v)
    for sg in (1, -1):
        pocket(t, sf, sg * 0.070 * k, t.yhip + 0.022 * k, 0.050 * k, 0.020 * k, off=0.0040)
    if belted:
        P = np.zeros((2, 3, 3))
        yb2 = t.yhip + 0.095 * k
        t._ly, t._ll = np.array([0, 2.0]), np.array([1, 1]) * abs(np.interp(yb2, t._jy, t._jl))
        belt(t, sf, yb2, 0.011 * k, TOP, True, 0.0050)
        del P
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.004)


def wcoat(t, seed=0, fur=True, belted=True):
    """damski płaszcz za kolano, z futrzanym albo wykładanym kołnierzem"""
    k = t.k
    t.shoes(low=True)
    kn = t.b.piv[SHIN_L][1]
    sf, yb = jacket(t, kn - 0.070 * k, ease=0.0120, waist=-0.008, pad=0.006, seed=seed, buttons=0, hem_cut=0, flare=0.017, nrow=52, v=False, yb=t.yneck - 0.004 * k, y_cuff=t.b.piv[HAND_L][1] + 0.002)
    top = t.yneck + 0.006 * k
    if fur:
        t.neck_ring(top + 0.018 * k, top - 0.024 * k, 0.0080, 0.0230 * k, 0.05, TAU - 0.05, TOP2, F_PLAIN, nu=41, nv=8, roll=0.010, back=0.006 * k, points=0.016 * k, taper=0.35, tip=0.006 * k)
        for side in (0, 1):
            t.cuff(side, t.b.piv[HAND_L][1] + 0.030 * k, t.b.piv[HAND_L][1] + 0.001, 0.0135, TOP2, F_PLAIN)
    else:
        t.neck_ring(top + 0.012 * k, top - 0.020 * k, 0.0050, 0.0250 * k, 0.05, TAU - 0.05, TOP, F_MAIN, nu=41, nv=6, roll=0.004, back=0.005 * k, points=0.020 * k, taper=0.35, tip=0.007 * k)
        t.neck_ring(top - 0.002 * k, top + 0.014 * k, 0.0030, 0.0036, 0, TAU, SHIRT, F_FINE, nu=33, nv=4, roll=0.0030, back=0.006 * k)
    for i in range(4):
        t.button(sf, 0.016 * k, t.ysh - 0.035 * k - i * 0.052 * k, 0.0052, BLACK, off=0.0050)
    for sg in (1, -1):
        pocket(t, sf, sg * 0.058 * k, t.yhip + 0.010 * k, 0.042 * k, 0.017 * k, off=0.0036)
    if belted:
        t._ly, t._ll = t._jy, t._jl
        belt(t, sf, t.yhip + 0.115 * k, 0.009 * k, TOP2 if not fur else TOP, True, 0.0050)
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.004, legs=True)


def peacoat(t, seed=0):
    k = t.k
    t.shoes(); t.trousers()
    top = t.yneck + 0.006 * k
    under_panel(t, SHIRT, F_PLAIN, 0.0040, t.ysh - 0.045 * k, 0.052)
    sf, yb = jacket(t, t.yhip - 0.075 * k, ease=0.0150, waist=0.0, pad=0.010, seed=seed, buttons=4, dbl=True, hem_cut=0, flare=0.008, lap=1.35, yb=t.ysh - 0.045 * k, y_cuff=t.b.piv[HAND_L][1] - 0.002)
    t.neck_ring(top - 0.008 * k, top + 0.020 * k, 0.0032, 0.0052, 0, TAU, SHIRT, F_PLAIN, nu=33, nv=5, roll=0.003, back=0.005 * k)  # golf
    for sg in (1, -1):
        pocket(t, sf, sg * 0.062 * k, t.yhip + 0.020 * k, 0.010 * k, 0.040 * k, off=0.0032)
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.004)


def uniform(t, seed=0, odznaka=True):
    k = t.k
    t.shoes(); t.trousers(cuff=False)
    y_hem = t.yhip - 0.060 * k
    sf, _ = jacket(t, y_hem, ease=0.0110, pad=0.009, seed=seed, buttons=0, hem_cut=0, v=False, yb=t.yneck - 0.004 * k)
    top = t.yneck + 0.006 * k
    t.linen = (*t.cloth, sf)
    Q, n = shirt_collar(t, slot=TOP, fab=F_MAIN, th=0.0056, tip=(0.0250, -0.0205))
    for j, sg in ((5, 1), (Q.shape[1] - 6, -1)):  # numer komisariatu na rogach
        t.disc(Q[4, j], n[4, j], 0.0046 * k, METAL, F_METAL)
    yb = t.yhip + 0.100 * k
    for i in range(4):
        t.button(sf, 0.0012, t.yneck - 0.020 * k - i * 0.036 * k, 0.0042, METAL, F_METAL, off=0.0050)
    for i in range(2):
        t.button(sf, 0.0012, yb - 0.026 * k - i * 0.036 * k, 0.0042, METAL, F_METAL, off=0.0050)
    for sg in (1, -1):
        pocket(t, sf, sg * 0.043 * k, t.ysh - 0.055 * k, 0.034 * k, 0.012 * k)
        pocket(t, sf, sg * 0.058 * k, t.yhip + 0.035 * k, 0.044 * k, 0.016 * k)
        t.button(sf, sg * 0.043 * k, t.ysh - 0.058 * k, 0.0026, METAL, F_METAL, off=0.0050)
    t._ly, t._ll = t._jy, t._jl
    belt(t, sf, yb, 0.0095 * k, BLACK, True, 0.0055)
    if odznaka:
        shield(t, sf, 0.046 * k, t.ysh - 0.026 * k, 0.0135 * k)
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.010)


def shield(t, sf, a, y, r):
    """odznaka: tarcza z orłem u góry"""
    q = np.array([(0, 1.18), (0.30, 1.02), (0.62, 1.10), (0.80, 0.80), (0.74, 0.30), (0.70, -0.25), (0.48, -0.75), (0, -1.10)])
    q = np.r_[q, q[-2::-1] * [-1, 1]] * [0.86, 1.0] * r
    rows = [sf(a + q[:, 0] * f, y + q[:, 1] * f, np.full(len(q), o)) for f, o in ((1.0, 0.0010), (0.95, 0.0040), (0.74, 0.0044), (0.66, 0.0056), (0.0, 0.0068))]
    P = np.array(rows)
    t.tube(P, P[..., 0], METAL, F_METAL, t.weights(P.reshape(-1, 3), 'szata'), ((1, 1), (2, 2), None))


def star(t, sf, a, y, r):
    """odznaka: pięcioramienna gwiazda"""
    an = np.arange(11) / 10 * TAU
    rr = np.where(np.arange(11) % 2 == 0, r, r * 0.5)
    ring = np.stack([a + np.sin(an) * rr, y + np.cos(an) * rr], 1)
    rows = []
    for f, o in ((1.0, 0.0008), (0.94, 0.0036), (0.0, 0.0062)):
        rows.append(sf(a + (ring[:, 0] - a) * f, y + (ring[:, 1] - y) * f, np.full(11, o)))
    P = np.array(rows)
    t.tube(P, P[..., 0], METAL, F_METAL, t.weights(P.reshape(-1, 3), 'szata'), ((1, 1), None, None))


def cassock(t, seed=0):
    k = t.k
    t.shoes()
    sf, _ = jacket(t, 0.060 * k, ease=0.0100, waist=-0.002, pad=0.006, seed=seed, buttons=0, hem_cut=0, flare=0.030, nrow=60, v=False, yb=t.yneck - 0.004 * k)
    top = t.yneck + 0.006 * k
    t.neck_ring(top - 0.006 * k, top + 0.013 * k, 0.0048, 0.0044, 0, TAU, TOP, F_PLAIN, nu=33, nv=3, back=0.007 * k)
    t.neck_ring(top + 0.002 * k, top + 0.0175 * k, 0.0040, 0.0036, 0, TAU, WHITE, F_FINE, nu=33, nv=3, back=0.007 * k)
    for i in range(16):
        t.button(sf, 0.0012, t.yneck - 0.014 * k - i * 0.030 * k, 0.0028, BLACK, off=0.0042)
    t._ly, t._ll = t._jy, t._jl
    belt(t, sf, t.yhip + 0.105 * k, 0.016 * k, TOP2, False, 0.0045)
    yc = t.ysh - 0.075 * k  # krzyż na łańcuszku
    for w, h_ in ((0.0022, 0.017), (0.0105, 0.0022)):
        dy = 0.005 * k if w > h_ else 0
        t.patch(sf, [(-w, yc + dy + h_), (-w, yc + dy - h_)], [(w, yc + dy + h_), (w, yc + dy - h_)], 0.0058, METAL, F_METAL, nu=3, edge=0.0008, lod=(1, 0, 0))
    for sg in (1, -1):
        t.patch(sf, [(sg * 0.030 * k, t.yneck - 0.006 * k), (sg * 0.0002, yc + 0.018 * k)], [(sg * 0.0312 * k, t.yneck - 0.006 * k), (sg * 0.0014, yc + 0.018 * k)], 0.0036, METAL, F_METAL, nu=2, edge=0, lod=(1, 0, 0))
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.010)


def barman(t, seed=0):
    """barman: kamizelka, muszka i długi czarny fartuch przewiązany w pasie, aż za kolana"""
    k = t.k
    i = vest(t, seed=seed, bow=True, watch=False)
    y0, y1 = t.yhip + 0.088 * k, t.b.piv[SHIN_L][1] - 0.085 * k
    t.torso(y0 - (y0 - y1) * np.linspace(0, 1, 30), lambda y: 0.0125 + 0.0020 * smooth(y0, t.yhip, y), BLACK, F_MAIN, cols=(-2.35, 2.35), flare=lambda y: 0.010 * smooth(t.yhip, y1, y), lod=((1, 1), (2, 2), (4, 3)))
    belt(t, t.g.sf, y0 - 0.006 * k, 0.0085 * k, BLACK, False, 0.0092)
    return i


def apron(t, seed=0):
    """piekarz: koszula z podwiniętymi rękawami i długi fartuch na szelkach"""
    k = t.k
    t.shoes(); t.trousers()
    yw = t.yhip + 0.100 * k
    g, hands = blouse(t, SHIRT, sleeves='rolled', seed=seed, y_low=yw - 0.030 * k)
    sf = g.sf
    shirt_collar(t, on=t.linen[:2], oh=0.0062)
    y0, y1 = t.ysh - 0.050 * k, t.b.piv[SHIN_L][1] + 0.005
    u = np.linspace(0, 1, 30)
    nl = lambda a: 0.120 * k * smooth(0.55, 1.05, np.abs(a))
    t.torso(y0 - (y0 - y1) * u, lambda y: 0.0125, TOP, F_PLAIN, cols=(-1.75, 1.75), neckline=nl, flare=lambda y: 0.010 * smooth(t.yhip, y1, y), lod=((1, 1), (2, 2), (4, 3)))
    for sg in (1, -1):
        t.patch(sf, [(sg * 0.036 * k, t.yneck + 0.001), (sg * 0.036 * k, y0 - 0.004)], [(sg * 0.045 * k, t.yneck + 0.001), (sg * 0.045 * k, y0 - 0.004)], 0.0046, TOP, F_PLAIN, nu=3, edge=0.0008, lod=(1, 1, 0))
    remember_from(t, sf)
    belt(t, sf, yw + 0.004, 0.006 * k, TOP, False, 0.0105, F_PLAIN)
    return dict(neck=t.yneck + 0.004 * k, hands=hands)


def remember_from(t, sf):
    pass


def bare(t, seed=0):
    """bokser: nagi tors, spodenki z szerokim pasem, wysokie buty, rękawice"""
    k = t.k
    t.shoes()
    t.trousers(waist=t.yhip + 0.085 * k, ease=0.016, bottom=0.062, y_end=t.yhip - 0.115 * k, cuff=False, short=True, fab=F_FINE)
    y = t.yhip + 0.080 * k
    ys = np.linspace(y + 0.010 * k, y - 0.012 * k, 5)
    t.torso(ys, lambda q: 0.0062, TOP2, F_FINE, fold=0, nu=40, lod=((1, 1), (2, 2), (4, 4)))
    for side in (0, 1):
        f, s_ = (FOOT_L, FOOT_R)[side], (SHIN_L, SHIN_R)[side]
        m = self_leg = (t.leg[side] > 0.5) & (t.P[:, 1] > 0.02)
        ys = np.linspace(0.150, 0.030, 12) * k
        H, C = t.support(m & (t.P[:, 2] < 0.055), ys, nth=48, harm=7)
        P, s, _ = t.ring(H + 0.0042, C, ys, 18)
        t.tube(P, s, SHOES, F_LEATHER, no_bone(t.weights(P.reshape(-1, 3), self_leg), f, s_) if False else t.weights(P.reshape(-1, 3), self_leg), ((1, 1), (2, 2), (4, 3)))
        hb = (HAND_L, HAND_R)[side]
        sg = 1 - 2 * side
        w = t.b.piv[hb]
        th, v = np.linspace(0, TAU, 21)[None, :], np.linspace(0, 1, 13)[:, None]
        r = np.interp(v, [0, 0.12, 0.30, 0.42, 0.65, 0.88, 0.97, 1.0], [0.0215, 0.0235, 0.0205, 0.0265, 0.0345, 0.0300, 0.0170, 0.0010])
        P = np.stack([w[0] + r * 0.88 * np.sin(th) - sg * 0.002 * v, w[1] + 0.030 - 0.105 * v + 0 * th, w[2] + r * 1.12 * np.cos(th) + 0.012 * v], 2)
        t.tube(P, P[..., 0], TIE, F_LEATHER, t.bone(P, hb), ((1, 1), (2, 2), (4, 4)))
        r = np.interp(v, [0, 0.2, 0.7, 0.95, 1.0], [0.004, 0.0120, 0.0135, 0.0080, 0.0005])
        P = np.stack([w[0] - sg * 0.016 + r * np.sin(th), w[1] - 0.012 - 0.050 * v + 0 * th, w[2] + 0.034 + 0.006 * v + r * np.cos(th)], 2)
        t.tube(P, P[..., 0], TIE, F_LEATHER, t.bone(P, hb), ((1, 1), (2, 2), None))
    return dict(neck=y - 0.004, hands=9.0, bare=True)


def pearls(t, sf, y0, drop, w=0.034):
    k, n = t.k, 27
    for i in range(n):
        q = 2 * i / (n - 1) - 1
        t.button(sf, w * k * q, y0 - drop * k * (1 - q * q), 0.0026, WHITE, F_LEATHER, off=0.0044)


def dress(t, seed=0, style='day', long=False, sleeves='short', apr=False, beads=0.0, wrap=False):
    """suknia lat 30.: dopasowana góra, talia, spódnica krojona ze skosu, która opada w prawdziwych fałdach"""
    k = t.k
    t.shoes(low=True)
    kn = t.b.piv[SHIN_L][1]
    y_hem = (0.050 if long else kn / k - 0.062) * k
    yw = t.yhip + 0.120 * k
    ev = style == 'evening'
    top = t.yneck + (-0.004 if ev else 0.002) * k
    fl = lambda y, a: 0.003 * smooth(yw, t.yhip, y) + (0.019 if not long else 0.036) * k * smooth(t.yhip, y_hem, y) ** 1.25 * (1 + 0.42 * np.cos(6 * a + 0.8 * np.sin(2 * a)))
    arm, fore = np.linalg.norm(t.b.piv[ARM_L] - t.b.piv[FORE_L]), np.linalg.norm(t.b.piv[FORE_L] - t.b.piv[HAND_L])
    wy = t.b.piv[HAND_L][1]
    if ev:
        end, R = 0.045 * k, None
    elif sleeves == 'long':
        end, R = arm + fore - 0.010, (0.029, 0.0295, 0.0290, 0.0245)
    else:
        end, R = 0.090 * k, (0.031, 0.0350, 0.0360, 0.0350)
    g = upper(t, TOP, F_MAIN, None, 0.0018 if ev else 0.0024, 0.0017, R=R, end=end, hull=lambda y: 0.0018 + 0.0012 * (not ev), skirt=(y_hem, fl, max(10, int((t.yhip + 0.03 * k - y_hem) / 0.0095))),
              lv=1.012 if ev else 1.035, lu=1.0 if ev else 1.02, anc=(30, 4, 14 if ev else 7), neck=(0.002, 0.010), seed=seed, bend=9e-9, time=0.9)
    sf = g.sf
    fab = F_FINE if ev else F_MAIN
    if ev:  # głęboki, miękki dekolt na ramiączkach, plecy odsłonięte
        for _ in range(2):  # wąskie ramiączka potrzebują gęstej siatki
            g.refine((g.P[:, 1] > t.ysh - 0.055 * k) & (np.abs(np.abs(g.P[:, 0]) - 0.056 * k) < 0.016 * k))
        x, y, z = np.abs(g.P[:, 0]), g.P[:, 1], g.P[:, 2]
        zc = np.interp(y, g.ys[::-1], g.cz[::-1])
        fr = smooth(-0.045, 0.030, z - zc)
        line = t.ysh - (0.040 + 0.016 * gauss(x, 0.024 * k) - 0.016 * gauss(x - 0.052 * k, 0.026 * k)) * k * fr - (0.080 + 0.024 * gauss(x, 0.034 * k)) * (1 - fr) * k + 0.004 * k - 0.046 * k * smooth(0.060 * k, 0.078 * k, x) * fr
        strap = (0.0042 + 0.0055 * smooth(t.ysh - 0.005, t.ysh - 0.04, y)) * k - np.abs(x - (0.053 + 0.004 * smooth(t.ysh, t.ysh - 0.04, y)) * k)
        g.cut(np.where(g.arm.max(1) > 0.5, -0.02, np.maximum(line - y, strap)))
        g.P = g.P + g.N * (0.0016 * smooth(t.ysh - 0.060 * k, t.ysh - 0.040 * k, g.P[:, 1]))[:, None]  # ramiączka leżą na skórze
        hands = 9.0
    else:
        a = g.arc(g.P)
        if wrap:  # dekolt w szpic
            cut_v(t, g, (t.yneck - 0.066 * k, t.yneck, 0.023 * k))
        else:
            g.cut(np.where(g.P[:, 2] > 0, top - 0.030 * k * gauss(a, 0.022 * k) - g.P[:, 1], 1))
        hands = wy + 0.004 if sleeves == 'long' else t.ysh - 0.080 * k
    g.emit(TOP, fab, (8200, 1400, 300), lip=0.0020)
    belt(t, sf, yw, (0.007 if not ev else 0.010) * k, TOP2, not ev, 0.0028)
    if not ev:
        for side in (0, 1):
            if sleeves == 'long':
                t.cuff(side, wy + 0.022, wy - 0.001, 0.0046, TOP2, F_PLAIN)
        # szeroki kołnierz i guziki
        if wrap:
            shirt_collar(t, slot=TOP, fab=F_MAIN, op=0.80, tip=(0.0430, -0.0290))
        else:
            collar(t, TOP2, F_FINE, t.yneck + 0.000 * k, 0.0070, lambda w: 0.030 + 0.012 * gauss(w - 0.1, 0.5), a0=0.10, gap=0.0024, spread=0.10, off=0.0062, lay=0.66, dip=0.010, back=0.006, thick=0.0018)
        for i in range(wrap, 4):
            t.button(sf, 0, t.ysh - 0.030 * k - i * 0.026 * k, 0.0032, TOP2, F_FINE, off=0.003)
    if beads:
        pearls(t, sf, t.yneck - 0.014 * k, beads)
    if apr:  # biały fartuch kelnerski/domowy na sukni
        y0, y1 = t.ysh - 0.050 * k, y_hem + 0.050 * k
        u = np.linspace(0, 1, 26)
        t.torso(y0 - (y0 - y1) * u, lambda y: 0.0070, TOP2, F_FINE, cols=(-1.35, 1.35), neckline=lambda a: 0.110 * k * smooth(0.45, 0.95, np.abs(a)), flare=lambda y: fl(y, 0.26) + 0.007, lod=((1, 1), (2, 2), (4, 3)))
        belt(t, sf, yw, 0.009 * k, TOP2, False, 0.0070)
    return dict(neck=(t.ysh - 0.12 * k) if ev else top - (0.040 if wrap else 0.034) * k, hands=hands, legs=True, evening=ev, open=0.070 * k if wrap else 0)
