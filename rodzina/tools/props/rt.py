"""Mały śledzik promieni (embree przez trimesh): wypalanie witryn, liści i podglądy modeli."""
import numpy as np
import trimesh

import gltf


class Scene:
    def __init__(self):
        self.P, self.N, self.uv, self.F, self.mi, self.mats, self.n = [], [], [], [], [], [], 0

    def add(self, meshes, M=np.eye(4), tint=(1, 1, 1)):
        R = M[:3, :3]
        for m in meshes:
            self.P.append(m.P @ R.T + M[:3, 3])
            N = m.N @ np.linalg.inv(R)
            self.N.append(N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9))
            self.uv.append(m.uv); self.F.append(m.F + self.n); self.n += len(m.P)
            self.mi.append(np.full(len(m.F), len(self.mats))); self.mats.append((m.mat, np.array(tint, float)))
        return self

    def done(self):
        self.P, self.N, self.uv, self.F, self.mi = map(np.concatenate, (self.P, self.N, self.uv, self.F, self.mi))
        self.m = trimesh.Trimesh(self.P, self.F, process=False)
        self.any_alpha = any(m.alpha for m, _ in self.mats)
        return self

    def attr(self, tri, loc):
        """barwa liniowa, normalna (z mapą), szorstkość, metal, alfa w punktach trafienia"""
        b = trimesh.triangles.points_to_barycentric(self.m.triangles[tri], loc)
        f = self.F[tri]
        N = (self.N[f] * b[..., None]).sum(1); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
        uv = (self.uv[f] * b[..., None]).sum(1)
        col, ro, me, al = np.ones((len(tri), 3)), np.full(len(tri), 0.6), np.zeros(len(tri)), np.ones(len(tri))
        for k in np.unique(self.mi[tri]):
            q = np.flatnonzero(self.mi[tri] == k)
            mt, tint = self.mats[k]
            if mt.col:
                c = gltf.sample(gltf.image(mt.col, None, 'RGBA' if mt.alpha else 'RGB'), uv[q])
                col[q] = c[:, :3] ** 2.2
                if mt.alpha:  # JPG nie ma alfy: tło liści jest czarne
                    al[q] = np.minimum(c[:, 3], np.clip(c[:, :3].max(1) * 9 - 0.55, 0, 1))
            col[q] *= mt.factor[:3] * tint
            if mt.arm:
                a = gltf.sample(gltf.image(mt.arm), uv[q]); ro[q], me[q] = a[:, 1], a[:, 2]
            else:
                ro[q], me[q] = mt.rough, mt.metal if mt.col else 0
            if mt.nrm:
                n = gltf.sample(gltf.image(mt.nrm), uv[q]) * 2 - 1
                if getattr(mt, 'rgb_rough', 0):  # nasze skany: B = szorstkość
                    ro[q] = n[:, 2] * 0.5 + 0.5; n[:, 2] = np.sqrt(np.clip(1 - n[:, 0] ** 2 - n[:, 1] ** 2, 0.05, 1))
                t = self.F[tri[q]]; e1, e2 = self.P[t[:, 1]] - self.P[t[:, 0]], self.P[t[:, 2]] - self.P[t[:, 0]]
                d1, d2 = self.uv[t[:, 1]] - self.uv[t[:, 0]], self.uv[t[:, 2]] - self.uv[t[:, 0]]
                r = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]
                r = np.where(np.abs(r) < 1e-12, 1e-12, r)[:, None]
                T = (e1 * d2[:, 1:] - e2 * d1[:, 1:]) / r; B = -(e2 * d1[:, :1] - e1 * d2[:, :1]) / r
                nn = N[q]
                T -= nn * (T * nn).sum(1, keepdims=True); T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
                B2 = np.cross(nn, T); B2 *= np.sign((B2 * B).sum(1, keepdims=True) + 1e-12)
                v = T * n[:, :1] + B2 * n[:, 1:2] + nn * np.maximum(n[:, 2:], 0.05)
                N[q] = v / np.linalg.norm(v, axis=1, keepdims=True)
        return col, N, ro, me, al

    def first(self, o, d):
        """pierwsze trafienie z pominięciem przezroczystych tekseli: (indeks promienia, trójkąt, punkt)"""
        n = len(o)
        tri, loc = np.full(n, -1), np.zeros((n, 3))
        act, oo = np.arange(n), o.copy()
        for _ in range(12 if self.any_alpha else 1):
            if not len(act):
                break
            l, r, t = self.m.ray.intersects_location(oo[act], d[act], multiple_hits=False)
            i = act[r]
            if self.any_alpha:
                a = self.attr(t, l)[4]
                ok = a > 0.45
                tri[i[ok]], loc[i[ok]] = t[ok], l[ok]
                act = i[~ok]; oo[act] = l[~ok] + d[act] * 1e-4
            else:
                tri[i], loc[i] = t, l
                break
        q = np.flatnonzero(tri >= 0)
        return q, tri[q], loc[q]

    def blocked(self, o, d, far=None):
        if far is None:
            return self.m.ray.intersects_any(o, d)
        l, r, _ = self.m.ray.intersects_location(o, d, multiple_hits=False); b = np.zeros(len(o), bool); b[r] = np.linalg.norm(l - o[r], axis=1) < far[r] - 1e-3  # przeszkoda przed lampą
        return b


def hemi(n, rng):
    u, a = rng.random(len(n)), rng.random(len(n)) * 2 * np.pi
    r = np.sqrt(u)
    t = np.cross(n, np.where(np.abs(n[:, :1]) < 0.8, [[1.0, 0, 0]], [[0, 1.0, 0]])); t /= np.linalg.norm(t, axis=1, keepdims=True)
    b = np.cross(n, t)
    return t * (r * np.cos(a))[:, None] + b * (r * np.sin(a))[:, None] + n * np.sqrt(1 - u)[:, None]


def shade(sc, o, d, light, sky, spp, rng, bounce=1, bg=0.0, aux=None):
    """light: lista (położenie, promień, barwa); sky(d) -> barwa tła; jedno odbicie rozproszone i lustrzane"""
    out = np.zeros((len(o), 3)); out[:] = sky(d) if callable(bg) or bg is None else bg
    q, tri, loc = sc.first(o, d)
    if not len(q):
        return out, q
    col, N, ro, me, _ = sc.attr(tri, loc)
    V = -d[q]
    fl = (N * V).sum(1) < 0; N[fl] = -N[fl]
    P = loc + N * 1e-3
    if aux is not None:  # barwa, normalna i punkt trafienia (odszumianie, głębia)
        for k, v in (('a', col * (1 - me[:, None]) + (0.04 + col * me[:, None])), ('n', N), ('p', loc)):
            aux[k] = np.zeros((len(o), 3)); aux[k][q] = v
    E = np.zeros_like(P); S = np.zeros_like(P)
    F0 = 0.04 * (1 - me[:, None]) + col * me[:, None]
    a2 = np.maximum(ro, 0.12) ** 4
    for s in range(spp):
        for lp, rad, lc in light:
            L = np.array(lp) + rng.normal(size=P.shape) * rad - P
            r2 = (L ** 2).sum(1); L /= np.sqrt(r2)[:, None]
            nl = np.clip((N * L).sum(1), 0, 1)
            vis = ~(sc.blocked(P, L, np.sqrt(r2)) if getattr(sc, 'room', 0) else sc.blocked(P, L)) if len(P) else 0  # room: światło w zamkniętym pomieszczeniu
            H = L + V; H /= np.linalg.norm(H, axis=1, keepdims=True)
            nh, vh = np.clip((N * H).sum(1), 0, 1), np.clip((V * H).sum(1), 0, 1)
            D = a2 / (np.pi * (nh * nh * (a2 - 1) + 1) ** 2)
            I = (nl * vis / np.maximum(r2, 0.02))[:, None] * np.array(lc)
            E += I; S += I * (D * 0.25)[:, None] * (F0 + (1 - F0) * ((1 - vh) ** 5)[:, None])
        h = hemi(N, rng)
        if bounce:
            c, _ = shade(sc, P, h, light, sky, 1, rng, bounce - 1, None)
            E += c * np.pi
        else:
            E += np.where(sc.blocked(P, h)[:, None], 0, sky(h)) * np.pi
    r = 2 * (N * V).sum(1, keepdims=True) * N - V
    r = r + rng.normal(size=r.shape) * (ro ** 2 * 0.45)[:, None]; r /= np.linalg.norm(r, axis=1, keepdims=True)
    if bounce:
        c, _ = shade(sc, P, r, light, sky, 1, rng, 0, None)
        k = F0 + (1 - F0) * ((1 - np.clip((N * V).sum(1), 0, 1)) ** 5)[:, None] * (1 - ro[:, None]) ** 2
        S += c * k * spp
    out[q] = (col * (1 - me[:, None]) / np.pi * E + S) / spp
    return out, q


def camera(eye, at, fov, w, h, rng=None):
    eye, at = np.array(eye, float), np.array(at, float)
    f = at - eye; f /= np.linalg.norm(f)
    r = np.cross(f, [0, 1, 0]); r /= np.linalg.norm(r); u = np.cross(r, f)
    j = rng.random((h, w, 2)) if rng is not None else np.full((h, w, 2), 0.5)
    X = ((np.arange(w)[None, :] + j[..., 0]) / w * 2 - 1) * w / h * np.tan(np.radians(fov) / 2)
    Y = (1 - (np.arange(h)[:, None] + j[..., 1]) / h * 2) * np.tan(np.radians(fov) / 2)
    d = f + X[..., None] * r + Y[..., None] * u
    d /= np.linalg.norm(d, axis=2, keepdims=True)
    return np.tile(eye, (w * h, 1)), d.reshape(-1, 3)


def tone(x, ex=1.0):
    x = np.clip(x * ex, 0, None)
    return np.clip(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0, 1) ** (1 / 2.2)


def denoise(im, alb, nrm, z, it=4, sig=0.55):
    """filtr à-trous: wygładza samo oświetlenie (obraz / barwa), krawędzie wyznaczają normalne, głębia i barwa"""
    a = alb + 0.02; L = np.log(im / a + 0.04); z = z[..., None]
    k1 = np.array([1, 4, 6, 4, 1]) / 16
    for i in range(it):
        s = 1 << i; acc, w = np.zeros_like(L), np.zeros(L.shape[:2] + (1,))
        for y in range(-2, 3):
            for x in range(-2, 3):
                r = lambda q: np.roll(q, (y * s, x * s), (0, 1))
                g = k1[y + 2] * k1[x + 2] * np.exp(-((r(nrm) - nrm) ** 2).sum(2, keepdims=True) / 0.05 - np.abs(r(z) - z) / (0.012 * s) - ((r(a) - a) ** 2).sum(2, keepdims=True) / 0.02 - (((r(L) - L) ** 2).mean(2, keepdims=True) / (sig * 2.0 ** (1 - i)) ** 2 if i else 0))
                acc += r(L) * g; w += g
        L = acc / w
    return np.maximum(np.exp(L) - 0.04, 0) * a
