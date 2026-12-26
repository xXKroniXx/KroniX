"""Krawiec: ubrania z lat 30. szyte na przekrojach konkretnego ciała (funkcja podparcia obrysu + luz).

Każda część to regularna siatka, więc poziomy szczegółu powstają przez pomijanie wierszy i kolumn.
Kolory nadaje gra: wierzchołek niesie numer SLOTU (skóra, marynarka, krawat...), a nie barwę.
"""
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

    def add(self, P, uv, slot, fab, W, faces, sh=1.0, N=None, ed=None):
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
            z = np.zeros(n); self.b1.append(W[0]); self.b2.append(W[1]); self.w2.append(W[2]); self.b3.append(z); self.b4.append(z); self.w3.append(z); self.w4.append(z)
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

    def weights(self, P, mask=None, skirt=None):
        m = np.arange(len(self.P)) if mask is None else np.flatnonzero(mask)
        d, i = cKDTree(self.P[m]).query(P, k=12)
        w = 1 / (d + 0.004) ** 2
        G = (self.G[m][i] * (w / w.sum(1, keepdims=True))[..., None]).sum(1)
        for a, b, q in ((LID, HEAD, 1), (JAW, HEAD, 1), (HEAD, NECK, 1), (NECK, CHEST, 0.88)):  # kołnierz stoi, gdy szyja się obraca
            G[:, b] += G[:, a] * q; G[:, a] *= 1 - q
        return top2(G)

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

    def patch(self, sf, left, right, off, slot, fab=F_MAIN, nu=5, nv=None, edge=0.0016, lod=(1, 1, 0), sh=1.0, curl=0.0):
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
            o = np.full(len(u), off) + curl * np.sin(u * np.pi)
            if edge:
                o[[0, -1]] = -0.0006
                if i in (0, len(t) - 1):
                    o[:] = -0.0006
            rows.append(sf(q[:, 0], q[:, 1], o))
        P = np.array(rows)
        n = grid_normals(P, False)
        ref = P[len(P) // 2, P.shape[1] // 2]
        c = np.array([0, ref[1], self.cz(ref[1])])
        flip = (n[len(P) // 2, P.shape[1] // 2] @ (ref - c)) < 0
        s = np.cumsum(np.r_[np.zeros((1, P.shape[1])), np.linalg.norm(np.diff(P, axis=0), axis=2)], 0)
        us = np.cumsum(np.c_[np.zeros(len(P)), np.linalg.norm(np.diff(P, axis=1), axis=2)], 1)
        fc = [(1, 1), (max(1, 2 * lod[1]), 2) if lod[1] else None, (4, 4) if lod[2] else None]
        self.tube(P, us, slot, fab, self.weights(P.reshape(-1, 3), self.torso_mask), fc, np.stack([us, -s], 2), sh, flip, False)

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

    def neck_ring(self, y0, y1, r0, r1, a0, a1, slot, fab, nu=22, nv=4, roll=0.0, sh=1.0, dip=0.0, points=0.0, back=0.0, taper=0.0, spread=0.0, tip=0.0, lod=((1, 1), (1, 2), None)):
        """pas wokół szyi od kąta a0 do a1 (0 = przód): kołnierz; r = odstęp od szyi, points: długość rogów, spread: rozchylenie ku dołowi"""
        if not hasattr(self, 'nk'):  # czysty przekrój szyi i jej oś (szyja jest pochylona do przodu)
            m = (self.G[:, [HEAD, JAW, LID]].sum(1) < 0.97) & (self.arm[0] + self.arm[1] < 0.3) & (self.P[:, 1] > self.yneck - 0.05)
            yy = self.yneck + np.array([0.016, 0.024, 0.032]) * self.k
            H, C = self.support(m, yy, sy=0, harm=5)
            self.nk = H.mean(0), C[1], (C[2] - C[0]) / (yy[2] - yy[0]), yy[1], m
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

    def trousers(self, slot=PANTS, fab=F_MAIN, waist=None, ease=0.010, bottom=0.0405, cuff=True, y_end=0.020, knee=0.0, seed=5, short=False):
        waist = waist or self.yhip + 0.115 * self.k
        ys = np.linspace(waist, self.ycrotch - 0.004, 14)
        H, C = self.support(self.torso_mask | (self.leg[0] + self.leg[1] > 0.5), ys)
        P, s, _ = self.ring(H + 0.0045 + 0.004 * smooth(waist, self.ycrotch, ys)[:, None], C, ys, 40)
        m = (self.P[:, 1] < waist + 0.02) & (self.arm[0] + self.arm[1] < 0.5)
        self.tube(P, s, slot, fab, self.weights(P.reshape(-1, 3), m), ((1, 1), (2, 2), (3, 4)))
        for side in (0, 1):
            sg = 1 - 2 * side
            m = (self.leg[side] > 0.25) | ((self.P[:, 0] * sg > 0.0) & (self.P[:, 1] < self.yhip + 0.05) & (self.P[:, 1] > self.ycrotch - 0.01) & (self.arm[side] < 0.5))
            y0 = self.yhip + 0.02
            t = np.linspace(0, 1, 38)
            ys = y0 + (y_end - y0) * t
            H, C = self.support(m & (self.P[:, 1] > 0.03 * self.k), np.maximum(ys, 0.075 * self.k), nth=48, harm=6)
            th = np.arange(48) / 48 * TAU
            k = smooth(self.yhip - 0.03, self.b.piv[SHIN_L][1] - 0.05, ys)[:, None]
            tgt = bottom * self.k + 0.0075 * np.cos(th)[None, :] ** 2
            H = np.maximum(H + ease * 0.55, (H + ease) * (1 - k) + tgt * k)
            if not short:  # zaprasowany kant z przodu i z tyłu
                a = (th + np.pi) % TAU - np.pi
                H += 0.0036 * (gauss(a, 0.20) + gauss(np.abs(a) - np.pi, 0.20))[None, :] * smooth(self.yhip, self.yhip - 0.10, ys)[:, None]
            C[:, 1] += 0.004 * smooth(0.12, 0.02, ys)
            P, s, _ = self.ring(H, C, ys, 24)
            P[..., 0] = np.where(P[..., 0] * sg < 0.0012, 0.0012 * sg, P[..., 0])
            kn = self.b.piv[SHIN_L][1]
            kf = 0.35 + 0.8 * gauss(ys - kn, 0.05) + 1.5 * gauss(ys - y_end, 0.045) + 0.5 * gauss(ys - self.yhip, 0.06)
            Q = self.wrinkle(P, 1.0, k=(1, 3), fy=(60, 140), seed=seed + side)
            P = P + (Q - P) * (0.0021 * kf)[:, None, None]
            W = self.weights(P.reshape(-1, 3), m)
            W = no_bone(W, (FOOT_L, FOOT_R)[side], (SHIN_L, SHIN_R)[side])
            self.tube(P, s, slot, fab, W, ((1, 1), (2, 2), (4, 4)))
            if cuff and not short:
                Q = P[-5:].copy()
                Q[..., 1] = np.linspace(y_end + 0.021, y_end - 0.0005, 5)[:, None]
                c = Q.mean(1, keepdims=True)
                Q = c + (Q - c) * np.array([1.0, 1.045, 1.05, 1.05, 1.0])[:, None, None] * [1, 0, 1] + (Q - c) * [0, 1, 0]
                self.tube(Q, s[-5:], slot, fab, self.bone(Q, (SHIN_L, SHIN_R)[side]), ((1, 1), (2, 2), None), sh=0.94)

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
        self.tube(P, P[..., 0], slot, fab, self.weights(P.reshape(-1, 3), self.torso_mask), ((1, 1), None, None), flip=False)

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


def tie(t, sf, y0, y1, slot=TIE):
    k = t.k
    ym = y0 - 0.017 * k
    t.patch(sf, [(-0.0085 * k, y0 + 0.007 * k), (-0.0110 * k, y0 - 0.001 * k), (-0.0062 * k, ym + 0.003 * k)], [(0.0085 * k, y0 + 0.007 * k), (0.0110 * k, y0 - 0.001 * k), (0.0062 * k, ym + 0.003 * k)], 0.0100, slot, F_FINE, nu=5, edge=0.0025, lod=(1, 1, 1), curl=0.0028)
    t.patch(sf, [(-0.0058 * k, ym + 0.009 * k), (-0.0135 * k, ym - 0.05 * k), (-0.0190 * k, y1)], [(0.0058 * k, ym + 0.009 * k), (0.0135 * k, ym - 0.05 * k), (0.0190 * k, y1)], 0.0036, slot, F_FINE, nu=5, edge=0.0016, lod=(1, 1, 1), curl=0.0016)


def shirt_collar(t, wings=True, slot=SHIRT, dy=0.0):
    k, yn = t.k, t.yneck + dy
    t.neck_ring(yn + 0.001 * k, yn + 0.0160 * k, 0.0014, 0.0014, 0.06, TAU - 0.06, slot, F_FINE, nu=33, nv=3, dip=0.005 * k, back=0.008 * k)
    if wings:  # wykładany kołnierzyk o rozchylonych rogach
        t.neck_ring(yn + 0.0172 * k, yn + 0.0025 * k, 0.0024, 0.0056 * k, 0.20, TAU - 0.20, slot, F_FINE, nu=61, nv=6, roll=0.0010, dip=0.005 * k, back=0.008 * k, points=0.0115 * k, spread=0.40, tip=0.0085 * k)


def lapels(t, sf, yb, wide=1.0, peak=True, slot=TOP, a_top=0.036):
    """klapy od guzika yb do obojczyka, z ostrym czubkiem albo wcięciem, i kołnierz marynarki"""
    k = t.k
    yt = t.yneck + 0.002 * k
    L = yt - yb
    for sg in (1, -1):
        w = 0.043 * wide * k
        inn = lambda f: a_top * k * f ** 0.9 + 0.001
        fr = [1.0, 0.74, 0.70, 0.45, 0.2, 0.0]
        ot = [inn(0.74) + w * 0.72, inn(0.74) + w * (1.12 if peak else 0.98), inn(0.70) + w * 1.02, inn(0.45) + w * 0.80, inn(0.2) + w * 0.44, 0.004]
        y = [yb + L * f for f in fr]
        ytop = [yb + L * 0.735, y[1] + (0.010 * k if peak else 0), *y[2:]]
        inner = [(sg * inn((q - yb) / L), q) for q in [yb + L * 0.735, y[1], *y[2:]]]
        outer = [(sg * o, q) for o, q in zip(ot[0:1] + ot[1:], ytop)]
        t.patch(sf, inner, outer, 0.0052, slot, nu=6, edge=0.0022, lod=(1, 1, 1), curl=0.0022)
        # kołnierz: nad wcięciem, przechodzi na kark
        cin = [(sg * inn(f), yb + L * f) for f in (1.03, 0.90, 0.775)]
        cout = [(sg * (inn(f) + w * g), yb + L * f - h) for f, g, h in ((1.03, 0.62, 0.012 * k), (0.90, 0.78, 0.006 * k), (0.79, 0.66, 0.0))]
        t.patch(sf, cin, cout, 0.0048, slot, nu=5, edge=0.0022, lod=(1, 1, 0), curl=0.0018)
    t.neck_ring(yt + 0.008 * k, yt - 0.018 * k, 0.0095 * k, 0.0270 * k, 0.86, TAU - 0.86, slot, F_MAIN, nu=33, nv=6, roll=0.0040 * k, back=0.009 * k, taper=0.80, lod=((1, 1), (2, 2), (2, 4)))


def pocket(t, sf, a, y, w, h, off=0.0032, slot=TOP, tilt=0.0):
    t.patch(sf, [(a - w / 2, y + h / 2), (a - w / 2, y - h / 2 - tilt)], [(a + w / 2, y + h / 2 + tilt), (a + w / 2, y - h / 2)], off, slot, nu=4, edge=0.0014, lod=(1, 0, 0), sh=0.95)


def jacket(t, y_hem, ease=0.0105, waist=-0.004, pad=0.012, slot=TOP, seed=0, buttons=2, yb=None, hem_cut=0.016, flare=0.010, nrow=40, lap=1.0, peak=True, dbl=False, y_cuff=None, v=True):
    """marynarka albo płaszcz: zwraca powierzchnię do naszywek"""
    k = t.k
    yt = t.yneck + 0.012 * k
    u = np.linspace(0, 1, nrow)
    ys = yt - (yt - y_hem) * (0.45 * u ** 1.7 + 0.55 * u)
    yw = t.yhip + 0.115 * k
    e = lambda y: (ease * smooth(yt, t.ysh - 0.02, y) + 0.002 + waist * gauss(y - yw, 0.05 * k)) + 0.004 * smooth(t.yhip + 0.03, t.yhip - 0.06, y)
    fl = lambda y: flare * smooth(yw - 0.02, max(y_hem, t.ycrotch - 0.05), y)
    hem = (lambda a: hem_cut * gauss(a, 0.20)) if hem_cut else None
    t.under(slot)
    if yb is None:
        yb = yw + 0.012 * k
    sf, P, s = t.torso(ys, e, slot, pad=pad * k, hem=hem, flare=fl, seed=seed, vee=(yb, t.yneck + 0.002 * k, 0.036 * k) if v else None)
    for side in (0, 1):
        t.sleeve(side, y_cuff or t.b.piv[HAND_L][1] + 0.006, 0.0085, slot, seed=seed + 3)
    y_ = P[:, P.shape[1] // 2, 1]
    t._jy, t._jl = y_[::-1], ((s.max(1) - s.min(1)) / 2)[::-1]
    if yb is None:
        yb = yw + 0.012 * k
    if v:
        lapels(t, sf, yb, wide=lap, peak=peak, slot=slot)
    # krawędź zapięcia: cień szczeliny i zakładka
    ax = 0.030 * k if dbl else 0.0055
    lo = y_hem + hem_cut + 0.004
    t.patch(sf, [(ax, yb), (ax, lo)], [(ax + 0.0016, yb), (ax + 0.0016, lo)], 0.0004, slot, nu=2, edge=0, lod=(1, 1, 0), sh=0.30)
    t.patch(sf, [(-0.002, yb + 0.002), (-0.002, lo)], [(ax, yb + 0.002), (ax, lo)], 0.0016, slot, nu=3, edge=0.0010, lod=(1, 1, 0))
    for i in range(buttons):
        y = yb - 0.004 - i * 0.046 * k
        for a in ((0.026 * k, -0.030 * k) if dbl else (0.0012,)):
            t.button(sf, a, y, off=0.0045)
    return sf, yb


def bowtie(t, sf, y):
    k = t.k
    for sg in (1, -1):
        t.patch(sf, [(sg * 0.0015, y + 0.0030 * k), (sg * 0.0015, y - 0.0030 * k)], [(sg * 0.0185 * k, y + 0.0085 * k), (sg * 0.0185 * k, y - 0.0085 * k)], 0.0125, TIE, F_FINE, nu=5, edge=0.0014, lod=(1, 1, 0), curl=0.0022)
    t.patch(sf, [(-0.0036 * k, y + 0.0042 * k), (-0.0036 * k, y - 0.0042 * k)], [(0.0036 * k, y + 0.0042 * k), (0.0036 * k, y - 0.0042 * k)], 0.0155, TIE, F_FINE, nu=4, edge=0.0014, lod=(1, 1, 0), curl=0.0012)


def spats(t):
    """białe getry na butach"""
    for side in (0, 1):
        m = (t.G[:, [(FOOT_L, FOOT_R)[side], (SHIN_L, SHIN_R)[side]]].sum(1) > 0.5) & (t.P[:, 1] < 0.12 * t.k)
        ys = np.linspace(0.060, 0.022, 7) * t.k
        H, C = t.support(m & (t.P[:, 2] < 0.052), ys, nth=48, harm=7, sy=0)
        P, s, _ = t.ring(H + 0.0050, C, ys, 20)
        t.tube(P, s, WHITE, F_FINE, t.bone(P, (FOOT_L, FOOT_R)[side]), ((1, 1), (2, 2), None))


def suit(t, seed=0, dbl=False, three=False, square=True, bow=False, spat=False):
    k = t.k
    t.shoes(); t.trousers()
    if spat:
        spats(t)
    sf, yb = jacket(t, t.yhip - 0.055 * k, seed=seed, buttons=2 if not dbl else 3, dbl=dbl)
    top = t.yneck + 0.006 * k
    shirt_front(t, sf, top, yb + 0.004, 0.040 * k)
    if three:  # kamizelka widoczna w wycięciu
        for sg in (1, -1):
            t.patch(sf, [(sg * 0.026 * k, t.ysh - 0.028 * k), (sg * 0.001, yb + 0.030 * k), (0, yb)], [(sg * 0.040 * k, t.ysh - 0.028 * k), (sg * 0.028 * k, yb + 0.030 * k), (sg * 0.003, yb)], 0.0030, TOP2, F_MAIN, nu=4, edge=0.0012)
    if bow:
        bowtie(t, sf, top - 0.007 * k)
    else:
        tie(t, sf, top - 0.002, yb + (0.020 if three else 0.006) * k)
    shirt_collar(t)
    for sg in (1, -1):
        pocket(t, sf, sg * 0.062 * k, t.yhip + 0.030 * k, 0.050 * k, 0.017 * k)
        t.cuff(0 if sg > 0 else 1, t.b.piv[HAND_L][1] + 0.016, t.b.piv[HAND_L][1] - 0.003, 0.0052, SHIRT, F_FINE)
    pocket(t, sf, 0.064 * k, t.ysh - 0.060 * k, 0.034 * k, 0.0085 * k, off=0.0026, tilt=0.002)
    if square:
        t.patch(sf, [(0.053 * k, t.ysh - 0.044 * k), (0.053 * k, t.ysh - 0.056 * k)], [(0.066 * k, t.ysh - 0.040 * k), (0.072 * k, t.ysh - 0.056 * k)], 0.0022, SHIRT, F_FINE, nu=4, edge=0.001, lod=(1, 0, 0))
    return dict(neck=t.yneck + 0.006 * k, hands=t.b.piv[HAND_L][1] + 0.012)


# ---- wspólne kawałki
def belt(t, sf, y, h=0.0085, slot=BLACK, buckle=True, off=0.0042):
    """pas na obrysie tułowia: pierścień trochę większy od ubrania pod spodem"""
    a = np.linspace(-1, 1, 49)
    per = 2 * sf_len(t, y)
    P = np.array([sf(a * per / 2, np.full(49, y + d), np.full(49, o)) for d, o in ((h, 0.0004), (h * 0.8, off), (-h * 0.8, off), (-h, 0.0004))])
    P[:, -1] = P[:, 0]
    s = np.repeat((a * per / 2)[None], 4, 0)
    t.tube(P, s, slot, F_LEATHER, t.weights(P.reshape(-1, 3), t.torso_mask), ((1, 1), (1, 2), (3, 4)), uv=np.stack([s, P[..., 1]], 2))
    if buckle:
        w, g = 0.011 * t.k, h * 1.15
        t.patch(sf, [(-w, y + g), (-w, y - g)], [(w, y + g), (w, y - g)], off + 0.0022, METAL, F_METAL, nu=4, edge=0.002, lod=(1, 1, 0))


def sf_len(t, y):
    return float(np.interp(y, t._ly, t._ll))


def remember(t, P, s):
    y = P[:, P.shape[1] // 2, 1]
    o = np.argsort(y)
    t._ly, t._ll = y[o], ((s.max(1) - s.min(1)) / 2)[o]


def body_top(t, y_hem, slot, ease=0.0062, fab=F_FINE, seed=0, nrow=34, **kw):
    """dopasowana góra (koszula, kamizelka, suknia) z powierzchnią do naszywek"""
    k = t.k
    yt = kw.pop('ytop', t.yneck + 0.004 * k)
    u = np.linspace(0, 1, nrow)
    ys = yt - (yt - y_hem) * (0.40 * u ** 1.6 + 0.60 * u)
    e = lambda y: 0.0012 + ease * smooth(yt, t.ysh - 0.02, y)
    if 'armhole' not in kw:
        t.under(slot, fab)
    sf, P, s = t.torso(ys, e, slot, fab, seed=seed, **kw)
    remember(t, P, s)
    return sf


def rolled(t, slot, fab=F_FINE, seed=0, ease=0.0085, roll=True, y=None):
    """rękawy podwinięte pod łokieć"""
    el = t.b.piv[FORE_L][1]
    ye = y or el - 0.030 * t.k
    for side in (0, 1):
        t.sleeve(side, ye, ease, slot, fab, nv=24, seed=seed + 11, fold=0.0030)
        if roll:
            t.cuff(side, ye + 0.012, ye - 0.002, ease + 0.0022, slot, fab)
    return ye - 0.004


def long_sleeves(t, slot, fab=F_FINE, seed=0, ease=0.0080):
    wy = t.b.piv[HAND_L][1]
    for side in (0, 1):
        t.sleeve(side, wy + 0.012, ease, slot, fab, seed=seed + 11, fold=0.0034)
        t.cuff(side, wy + 0.017, wy - 0.001, 0.0050, slot, fab)
    return wy + 0.004


def braces(t, sf, y0, y1, slot=TOP2):
    k = t.k
    for sg in (1, -1):
        t.patch(sf, [(sg * 0.040 * k, y0), (sg * 0.036 * k, y1)], [(sg * 0.050 * k, y0), (sg * 0.045 * k, y1)], 0.0026, slot, F_PLAIN, nu=3, edge=0.0008, lod=(1, 1, 0))


def vest(t, seed=0, sleeves='long', tied=True, watch=True, bow=False):
    k = t.k
    t.shoes(); t.trousers()
    yw = t.yhip + 0.115 * k
    ax = t.xsh - 0.012 * k
    sf = body_top(t, yw - 0.040 * k, TOP, 0.0062, F_MAIN, seed, armhole=0.013 * k, pad=0.004, hem=lambda a: 0.010 * k * gauss(np.abs(a) - 1.0, 0.7), flare=lambda y: 0.004 * smooth(yw, yw - 0.04, y))
    yb, top = t.ysh - 0.055 * k, t.yneck + 0.004 * k
    t.patch(sf, [(-0.036 * k, top), (-0.030 * k, t.ysh), (-0.0015, yb)], [(0.036 * k, top), (0.030 * k, t.ysh), (0.0015, yb)], 0.0022, SHIRT, F_FINE, nu=11, nv=9, edge=0, lod=(1, 1, 1))
    for sg in (1, -1):  # obszycie wycięcia
        t.patch(sf, [(sg * 0.034 * k, top), (sg * 0.029 * k, t.ysh), (0, yb)], [(sg * 0.040 * k, top), (sg * 0.036 * k, t.ysh), (sg * 0.006 * k, yb - 0.002)], 0.0030, TOP, nu=3, edge=0.0010, lod=(1, 1, 0), sh=0.92)
        pocket(t, sf, sg * 0.045 * k, yw + 0.030 * k, 0.034 * k, 0.0075 * k, off=0.0026, tilt=0.003)
    t.patch(sf, [(0.0045, yb), (0.0045, yw - 0.026 * k)], [(0.0058, yb), (0.0058, yw - 0.026 * k)], 0.0004, TOP, nu=2, edge=0, lod=(1, 1, 0), sh=0.35)
    for i in range(5):
        t.button(sf, 0.0008, yb - 0.008 * k - i * 0.0215 * k, 0.0033, off=0.0032)
    if watch:  # dewizka
        a = np.linspace(0, 1, 12)
        t.patch(sf, [(0.002 + 0.043 * k * x, yw + 0.034 * k - 0.016 * k * np.sin(np.pi * x)) for x in a], [(0.002 + 0.043 * k * x, yw + 0.0315 * k - 0.016 * k * np.sin(np.pi * x)) for x in a], 0.0045, METAL, F_METAL, nu=2, edge=0, lod=(1, 0, 0))
    if bow:
        bowtie(t, sf, top - 0.004 * k)
    elif tied:
        tie(t, sf, top - 0.002, yb - 0.004)
    shirt_collar(t)
    hands = long_sleeves(t, SHIRT, seed=seed) if sleeves == 'long' else rolled(t, SHIRT, seed=seed)
    return dict(neck=top, hands=hands)


def shirt(t, seed=0, sleeves='rolled', sus=True, kerchief=False, overalls=False):
    k = t.k
    t.shoes(); t.trousers()
    yw = t.yhip + 0.100 * k
    sf = body_top(t, yw - 0.012 * k, TOP, 0.0095, F_FINE, seed, fold=0.0030)
    top = t.yneck + 0.004 * k
    t.patch(sf, [(-0.0045, t.yneck - 0.012 * k), (-0.0045, yw)], [(0.0045, t.yneck - 0.012 * k), (0.0045, yw)], 0.0014, TOP, F_FINE, nu=3, edge=0.0008, lod=(1, 1, 0), sh=0.96)
    for i in range(6):
        t.button(sf, 0, t.yneck - 0.024 * k - i * 0.030 * k, 0.0025, SHIRT, off=0.0026)
    if sus:
        braces(t, sf, t.yneck - 0.006 * k, yw)
    shirt_collar(t, slot=TOP)
    if kerchief:  # chustka na szyi
        t.neck_ring(top + 0.012 * k, top - 0.006 * k, 0.0050, 0.0105, 0, TAU, TIE, F_FINE, nu=33, nv=5, roll=0.004, back=0.005 * k, points=0.0)
        t.patch(sf, [(-0.0060, top - 0.002), (-0.0150, top - 0.026 * k), (-0.0040, top - 0.044 * k)], [(0.0060, top - 0.002), (0.0110, top - 0.022 * k), (-0.0010, top - 0.044 * k)], 0.0060, TIE, F_FINE, nu=5, edge=0.0014, lod=(1, 1, 0), curl=0.002)
    if overalls:  # ogrodniczki: karczek z kieszenią i szelki z klamrami
        yb = t.ysh - 0.055 * k
        t.patch(sf, [(-0.046 * k, yb), (-0.062 * k, yw - 0.004)], [(0.046 * k, yb), (0.062 * k, yw - 0.004)], 0.0036, PANTS, F_MAIN, nu=9, edge=0.0012, lod=(1, 1, 1))
        t.patch(sf, [(-0.024 * k, yb - 0.018 * k), (-0.024 * k, yb - 0.054 * k)], [(0.024 * k, yb - 0.018 * k), (0.024 * k, yb - 0.054 * k)], 0.0054, PANTS, F_MAIN, nu=5, edge=0.0012, lod=(1, 0, 0), sh=0.93)
        for sg in (1, -1):
            t.patch(sf, [(sg * 0.030 * k, t.yneck - 0.004), (sg * 0.034 * k, yb - 0.006)], [(sg * 0.043 * k, t.yneck - 0.004), (sg * 0.046 * k, yb - 0.006)], 0.0046, PANTS, F_MAIN, nu=3, edge=0.0008, lod=(1, 1, 0))
            t.button(sf, sg * 0.040 * k, yb - 0.006, 0.0042, METAL, F_METAL, off=0.0070)
    belt(t, sf, yw - 0.001)
    hands = rolled(t, TOP, seed=seed) if sleeves == 'rolled' else long_sleeves(t, TOP, seed=seed)
    return dict(neck=top, hands=hands)


def coat(t, seed=0, tied=True, belted=False, collar='lapel', shabby=False):
    """płaszcz do pół łydki, dwurzędowy"""
    k = t.k
    t.shoes(); t.trousers()
    kn = t.b.piv[SHIN_L][1]
    y_hem = kn - 0.045 * k
    v = collar == 'lapel'
    sf, yb = jacket(t, y_hem, ease=0.0165, waist=-0.003, pad=0.016, seed=seed, buttons=3, dbl=True, hem_cut=0, flare=0.013, nrow=52, lap=1.35, y_cuff=t.b.piv[HAND_L][1] - 0.002, v=v)
    top = t.yneck + 0.006 * k
    if v:
        shirt_front(t, sf, top, yb + 0.004, 0.040 * k)
        if tied:
            tie(t, sf, top - 0.002, yb + 0.006 * k)
        if not shabby:
            shirt_collar(t)
        else:  # szalik zamiast kołnierzyka
            t.neck_ring(top + 0.016 * k, top - 0.010 * k, 0.0060, 0.0130, 0, TAU, SHIRT, F_PLAIN, nu=33, nv=6, roll=0.006, back=0.004 * k)
    else:  # kurtka marynarska / szata: stójka
        t.neck_ring(top - 0.004 * k, top + 0.016 * k, 0.0060, 0.0072, 0.10, TAU - 0.10, TOP2, F_MAIN, nu=33, nv=4, back=0.007 * k, dip=0.004 * k)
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
    sf, yb = jacket(t, t.yhip - 0.075 * k, ease=0.0150, waist=0.0, pad=0.012, seed=seed, buttons=4, dbl=True, hem_cut=0, flare=0.008, lap=1.35, yb=t.ysh - 0.045 * k, y_cuff=t.b.piv[HAND_L][1] - 0.002)
    top = t.yneck + 0.006 * k
    shirt_front(t, sf, top, yb + 0.004, 0.040 * k)
    t.neck_ring(top - 0.008 * k, top + 0.020 * k, 0.0032, 0.0052, 0, TAU, SHIRT, F_PLAIN, nu=33, nv=5, roll=0.003, back=0.005 * k)  # golf
    for sg in (1, -1):
        pocket(t, sf, sg * 0.062 * k, t.yhip + 0.020 * k, 0.010 * k, 0.040 * k, off=0.0032)
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.004)


def uniform(t, seed=0):
    k = t.k
    t.shoes(); t.trousers(cuff=False)
    y_hem = t.yhip - 0.060 * k
    sf, _ = jacket(t, y_hem, ease=0.0110, pad=0.014, seed=seed, buttons=0, hem_cut=0, v=False, yb=t.yneck - 0.004 * k)
    top = t.yneck + 0.006 * k
    t.neck_ring(top - 0.010 * k, top + 0.015 * k, 0.0062, 0.0058, 0.008, TAU - 0.008, TOP2, F_MAIN, nu=33, nv=4, back=0.007 * k, dip=0.004 * k)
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
    star(t, sf, 0.046 * k, t.ysh - 0.030 * k, 0.0125 * k)
    return dict(neck=top, hands=t.b.piv[HAND_L][1] + 0.010)


def star(t, sf, a, y, r):
    """odznaka: pięcioramienna gwiazda"""
    an = np.arange(11) / 10 * TAU
    rr = np.where(np.arange(11) % 2 == 0, r, r * 0.5)
    ring = np.stack([a + np.sin(an) * rr, y + np.cos(an) * rr], 1)
    rows = []
    for f, o in ((1.0, 0.0008), (0.94, 0.0036), (0.0, 0.0062)):
        rows.append(sf(a + (ring[:, 0] - a) * f, y + (ring[:, 1] - y) * f, np.full(11, o)))
    P = np.array(rows)
    t.tube(P, P[..., 0], METAL, F_METAL, t.weights(P.reshape(-1, 3), t.torso_mask), ((1, 1), None, None))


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


def apron(t, seed=0):
    """piekarz: koszula z podwiniętymi rękawami i długi fartuch na szelkach"""
    k = t.k
    t.shoes(); t.trousers()
    yw = t.yhip + 0.100 * k
    sf = body_top(t, yw - 0.030 * k, SHIRT, 0.0090, F_FINE, seed, fold=0.0028)
    shirt_collar(t)
    y0, y1 = t.ysh - 0.050 * k, t.b.piv[SHIN_L][1] + 0.005
    u = np.linspace(0, 1, 30)
    nl = lambda a: 0.120 * k * smooth(0.55, 1.05, np.abs(a))
    t.torso(y0 - (y0 - y1) * u, lambda y: 0.0125, TOP, F_PLAIN, cols=(-1.75, 1.75), neckline=nl, flare=lambda y: 0.010 * smooth(t.yhip, y1, y), lod=((1, 1), (2, 2), (4, 3)))
    for sg in (1, -1):
        t.patch(sf, [(sg * 0.036 * k, t.yneck + 0.001), (sg * 0.036 * k, y0 - 0.004)], [(sg * 0.045 * k, t.yneck + 0.001), (sg * 0.045 * k, y0 - 0.004)], 0.0046, TOP, F_PLAIN, nu=3, edge=0.0008, lod=(1, 1, 0))
    remember_from(t, sf)
    belt(t, sf, yw + 0.004, 0.006 * k, TOP, False, 0.0062)
    return dict(neck=t.yneck + 0.004 * k, hands=rolled(t, SHIRT, seed=seed))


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


def dress(t, seed=0, style='day', long=False, sleeves='short', apr=False, beads=0.0):
    """suknia lat 30.: dopasowana góra, talia, spódnica poniżej kolan rozszerzana ze skosu"""
    k = t.k
    t.shoes(low=True)
    kn = t.b.piv[SHIN_L][1]
    y_hem = (0.050 if long else kn / k - 0.095) * k
    yw = t.yhip + 0.120 * k
    ev = style == 'evening'
    top = t.yneck + (-0.004 if ev else 0.002) * k
    nl = (lambda a: (0.092 * gauss(a, 0.62) + 0.050 * gauss(np.abs(a) - np.pi, 0.7) + 0.012) * k) if ev else (lambda a: 0.030 * k * gauss(a, 0.40))
    fl = lambda y: 0.004 * smooth(yw, t.yhip, y) + (0.030 if not long else 0.040) * k * smooth(t.yhip - 0.02, y_hem, y) ** 1.2
    e = lambda y: (0.0030 if ev else 0.0046) + 0.0022 * smooth(top, t.ysh - 0.03, y) - 0.0016 * gauss(y - yw, 0.03)
    u = np.linspace(0, 1, 58)
    if not ev:
        t.under(TOP, F_MAIN, 0.0004, y0=0.070, y1=0.020)
    sf, P, s = t.torso(top - (top - y_hem) * u, e, TOP, F_FINE if ev else F_MAIN, nu=64, neckline=nl, flare=fl, pleat=0.0060 * k, npl=7, seed=seed, fold=0.0012)
    remember(t, P, s)
    belt(t, sf, yw, (0.007 if not ev else 0.010) * k, TOP2, not ev, 0.0028)
    if ev:
        hands = 9.0
        for side in (0, 1):  # krótki, opadający rękawek
            t.sleeve(side, t.ysh - 0.050 * k, 0.0060, TOP, F_FINE, nv=12, seed=seed, wide=0.012, fold=0.003)
        hands = t.ysh - 0.046 * k
    elif sleeves == 'long':
        hands = long_sleeves(t, TOP, F_MAIN, seed=seed, ease=0.0062)
    else:
        for side in (0, 1):
            t.sleeve(side, t.ysh - 0.085 * k, 0.0060, TOP, F_MAIN, nv=18, seed=seed, puff=0.0055 * k, fold=0.0030)
            t.cuff(side, t.ysh - 0.078 * k, t.ysh - 0.090 * k, 0.0062, TOP2, F_PLAIN)
        hands = t.ysh - 0.080 * k
    if not ev:
        # szeroki kołnierz i kokarda
        t.neck_ring(t.yneck + 0.006 * k, t.yneck - 0.020 * k, 0.0030, 0.0270 * k, 0.07, TAU - 0.07, TOP2, F_FINE, nu=41, nv=6, roll=0.003, back=0.004 * k, points=0.010 * k, taper=0.35)
        for i in range(4):
            t.button(sf, 0, t.ysh - 0.030 * k - i * 0.026 * k, 0.0032, TOP2, F_FINE, off=0.003)
    if beads:
        pearls(t, sf, t.yneck - 0.014 * k, beads)
    if apr:  # biały fartuch kelnerski/domowy na sukni
        y0, y1 = t.ysh - 0.050 * k, y_hem + 0.050 * k
        u = np.linspace(0, 1, 26)
        t.torso(y0 - (y0 - y1) * u, lambda y: 0.0070, TOP2, F_FINE, cols=(-1.35, 1.35), neckline=lambda a: 0.110 * k * smooth(0.45, 0.95, np.abs(a)), flare=lambda y: fl(y) + 0.007, lod=((1, 1), (2, 2), (4, 3)))
        belt(t, sf, yw, 0.009 * k, TOP2, False, 0.0070)
    return dict(neck=(top - 0.125 * k) if ev else top - 0.034 * k, hands=hands, legs=True, evening=ev)
