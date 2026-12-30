"""Tkaniny we wnętrzach (pościel, obrusy): siatka opada na bryły, więc fałdy wychodzą same. Jednostki dowolne (tu: metry)."""
import numpy as np

import gltf


def rbox(c, h, r):
    """zaokrąglone pudło: odległość i kierunek na zewnątrz"""
    c, h = np.array(c, float), np.array(h, float) - r

    def f(P):
        q = P - c; d = np.clip(q, -h, h); v = q - d; l = np.linalg.norm(v, axis=1); ins = l < 1e-9
        n = v / np.maximum(l, 1e-9)[:, None]; di = l - r
        if ins.any():
            g = h - np.abs(q[ins]); a = g.argmin(1); n[ins] = 0; n[np.flatnonzero(ins), a] = np.sign(q[ins][np.arange(len(a)), a]); di[ins] = -g.min(1) - r
        return di, n
    return f


def disc(c, R, h, r):
    """okrągły blat: środek c, promień R, grubość h, zaokrąglenie r"""
    c = np.array(c, float)

    def f(P):
        q = P - c; rr = np.hypot(q[:, 0], q[:, 2]); a, b = np.maximum(rr - (R - r), 0), np.maximum(np.abs(q[:, 1]) - (h / 2 - r), 0); l = np.hypot(a, b)
        n = np.stack([a * q[:, 0] / np.maximum(rr, 1e-9), b * np.sign(q[:, 1]), a * q[:, 2] / np.maximum(rr, 1e-9)], 1) / np.maximum(l, 1e-9)[:, None]; ins = l < 1e-9; n[ins] = [0, 1, 0]
        return np.where(ins, -np.minimum(R - rr, h / 2 - np.abs(q[:, 1])), l - r), n
    return f


def drape(X0, Z0, sdf, y0, steps=420, it=10, stiff=0.5, bend=0.25, fr=0.5, thick=0.004, seed=0, damp=0.985, pull=None, noise=0.004):
    """X0, Z0: siatka tkaniny (n x m) w płaszczyźnie; sdf: lista brył; y0: skąd spada"""
    rng = np.random.default_rng(seed); n, m = X0.shape; P = np.stack([X0, np.full((n, m), y0), Z0], -1) + rng.normal(size=(n, m, 3)) * [noise * 0.2, noise, noise * 0.2]; V = np.zeros_like(P); R0 = P.copy(); R0[..., 1] = 0; dt = 1 / 90
    E = []
    for dx, dz, k in ((1, 0, 1), (0, 1, 1), (1, 1, stiff), (1, -1, stiff), (3, 0, bend), (0, 3, bend)):
        for c in range(2):
            i, j = np.meshgrid(np.arange(0, n - dx), np.arange(max(0, -dz), m - max(0, dz)), indexing='ij')
            q = ((i // max(dx, 1)) % 2 == c) if dx else (((j // max(dz, 1)) % 2) == c); i, j = i[q], j[q]; a, b = i * m + j, (i + dx) * m + j + dz; E.append((a, b, np.linalg.norm(R0.reshape(-1, 3)[a] - R0.reshape(-1, 3)[b], axis=1), k))
    P, V = P.reshape(-1, 3), V.reshape(-1, 3)
    for s in range(steps):
        V[:, 1] -= 9.8 * dt; V *= damp if s < steps * 0.7 else 0.95; O = P.copy(); P = P + V * dt
        if pull:
            P = pull(P, s / steps)
        for _ in range(it):
            for a, b, l, k in E:
                d = P[b] - P[a]; L = np.linalg.norm(d, axis=1); w = (k * 0.5 * (L - l) / np.maximum(L, 1e-9))[:, None] * d
                if k < 1 and k == bend:
                    w[L > l] = 0
                P[a] += w; P[b] -= w
        for f in sdf:
            di, nn = f(P); q = di < thick; mv = (thick - di[q])[:, None] * nn[q]; P[q] += mv; t = P[q] - O[q]; t -= nn[q] * (t * nn[q]).sum(1, keepdims=True); P[q] -= t * fr
        P[:, 1] = np.maximum(P[:, 1], thick); V = (P - O) / dt
    return P.reshape(n, m, 3)


def mesh(P, mat, name='tkanina', uv=1.0, thick=0.0, up=True):
    """siatka z grubością: wierzch, spód i zawinięty brzeg"""
    n, m = P.shape[:2]; N = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)
    if up and N[n // 2, m // 2, 1] < 0:
        N = -N
    i, j = np.meshgrid(np.arange(n), np.arange(m), indexing='ij'); st = np.linalg.norm(P[1, 0] - P[0, 0]); U = np.stack([i * st * uv, j * st * uv], -1)
    a, b = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij'); k = (a * m + b).ravel(); F = np.r_[np.c_[k, k + 1, k + m + 1], np.c_[k, k + m + 1, k + m]]
    out = [gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), U.reshape(-1, 2), F, mat, name)]
    if thick:
        Q = P - N * thick; out.append(gltf.Mesh(Q.reshape(-1, 3), -N.reshape(-1, 3), U.reshape(-1, 2), F[:, ::-1], mat, name))
        for A, B, un in ((P[0], Q[0], U[0]), (P[-1], Q[-1], U[-1]), (P[:, 0], Q[:, 0], U[:, 0]), (P[:, -1], Q[:, -1], U[:, -1])):
            l = len(A); X = np.r_[A, B]; q = np.arange(l - 1); G = np.r_[np.c_[q, q + 1, q + l + 1], np.c_[q, q + l + 1, q + l]]; fn = np.cross(X[G[:, 1]] - X[G[:, 0]], X[G[:, 2]] - X[G[:, 0]]).sum(0); c = P.reshape(-1, 3).mean(0); s = 1 if (fn * (A.mean(0) - c)).sum() > 0 else -1
            nn = np.tile(fn * s / max(np.linalg.norm(fn), 1e-12), (2 * l, 1)); out.append(gltf.Mesh(X, nn, np.r_[un, un], G if s > 0 else G[:, ::-1], mat, name))
    return out


def pillow(w, d, h, mat, seed=0, n=48, name='poduszka'):
    """poduszka: dwa płaty wypchane w środku, zmarszczki przy szwie"""
    g = np.linspace(-1, 1, n); X, Z = np.meshgrid(g, g, indexing='ij'); rng = np.random.default_rng(seed); a, b = 1 - np.abs(X) ** 2.6, 1 - np.abs(Z) ** 2.6; H = np.clip(a * b, 0, 1) ** 0.42
    e = 1 - 0.07 * (1 - np.abs(Z) ** 2) * np.abs(X) ** 6; e2 = 1 - 0.09 * (1 - np.abs(X) ** 2) * np.abs(Z) ** 6; ph = rng.random(6) * 6.28; W = np.zeros_like(X)
    for q in range(6):
        an = np.arctan2(Z, X); W += np.sin(an * (7 + 3 * q) + ph[q] + np.hypot(X, Z) * 2) * 0.018 / (1 + q * 0.5)
    W *= np.clip(np.hypot(X, Z), 0, 1) ** 2 * (H > 0.02); out = []
    for s in (1, -1):
        Y = s * (H + W * H) * h * (0.62 if s > 0 else 0.38); P = np.stack([X * e * w / 2, Y, Z * e2 * d / 2], -1); N = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)
        if (N[n // 2, n // 2, 1] < 0) == (s > 0):
            N = -N
        i, j = np.meshgrid(np.arange(n - 1), np.arange(n - 1), indexing='ij'); k = (i * n + j).ravel(); F = np.r_[np.c_[k, k + 1, k + n + 1], np.c_[k, k + n + 1, k + n]]
        out.append(gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.stack([X, Z], -1).reshape(-1, 2) * 1.5, F if s > 0 else F[:, ::-1], mat, name))
    return out
