"""Skóra dłoni przypięta do kości według budowy ręki, a nie gotowych wag: nad każdym stawem przejście jest tak szerokie, jak skóra naprawdę się przesuwa,
fałd między palcami idzie za sąsiednimi palcami, a płetwa kciuka rozkłada się między śródręcze i kciuk. Do czterech kości na wierzchołek
(17 kości i półobroty stawów), więc przy pełnym zgięciu nic się nie rozciąga jak guma.
hand_weights(H) -> B (n x 4), W (n x 4).  python3 skora.py: mierzy rozciąganie skóry w losowych pozach i w chwytach"""
import os
import sys

import numpy as np
import scipy.sparse as sp

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'props')]
rad = np.radians
sm = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))
nz = lambda v: v / np.linalg.norm(v, axis=-1, keepdims=True)


def edges(F):
    return np.unique(np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1), axis=0)


def smoother(F, n):
    E = edges(F); A = sp.coo_matrix((np.ones(len(E)), (E[:, 0], E[:, 1])), (n, n)); A = (A + A.T).tocsr(); return sp.diags(1 / np.asarray(A.sum(1)).ravel()) @ A


def segd(P, a, b):
    u = b - a; s = np.clip((P - a) @ u / (u @ u), 0, 1); return np.linalg.norm(P - a - s[:, None] * u, axis=1), s


def hand_weights(H, NB=17, nb=4, MC=15.0, PI=11.0, DI=7.5, SH=8.0, TM=13.0, TI=10.0, WR=17.0, SIG=6.5, web=(0.22, 0.52), it=3):
    """MC, PI, DI: połowa szerokości przejścia nad nasadą palca, stawem środkowym i końcowym [mm]; SH: od strony wnętrza dłoni palec zaczyna się dalej;
    TM, TI: stawy kciuka; WR: nadgarstek; web: przejście w płetwie kciuka (udział odległości od kości śródręcza)"""
    P, N, n = H.P, H.N, len(H.P); bone = lambda f, k: 2 + (f - 1) * 3 + (k - 1); D = smoother(H.F, n); dirs = {b: nz(H.tail[b] - H.piv[b]) for b in range(2, NB)}

    def blur(x, k):  # wygładzenie po powierzchni skóry (sąsiedni palec to daleko)
        for _ in range(k):
            x = 0.45 * x + 0.55 * (D @ x)
        return x

    def joint(b, prev, w, shift=0.0):  # ułamek zgięcia stawu: 0 przed nim, 1 za nim
        return blur(sm(((P - H.piv[b]) @ nz(dirs[b] + prev) - shift + w) / (2 * w)), it)

    def bend(X, p, b, t):  # to, co niosła kość p, rozkłada się: p -> półobrót -> b
        m = X[:, p].copy(); X[:, p] = m * np.clip(1 - 2 * t, 0, 1); X[:, NB + b - 1] += m * (1 - np.abs(2 * t - 1)); X[:, b] += m * np.clip(2 * t - 1, 0, 1)
    # do którego palca należy skóra: na palcu wprost, w dłoni według odległości od osi
    own = np.stack([H.G[:, [bone(f, k) for k in (1, 2, 3)]].sum(1) for f in range(1, 6)], 1); lat = []
    for f in range(2, 6):
        q = P - H.piv[bone(f, 1)]; d = dirs[bone(f, 1)]; lat.append((q - (q @ d)[:, None] * d) @ H.ac)
    g = np.exp(-(np.array(lat).T / SIG) ** 2) + 1e-9; g /= g.sum(1, keepdims=True); o = own[:, 1:]; k = sm((o.max(1) - 0.35) / 0.4)[:, None]
    phi = blur(g * (1 - k) + k * o / np.maximum(o.sum(1, keepdims=True), 1e-9), 5) ** 1.3; phi /= phi.sum(1, keepdims=True)
    # płetwa kciuka: między kośćmi śródręcza a kciukiem
    W0 = H.piv[1]; thumb = np.minimum(segd(P, H.piv[bone(1, 1)], H.tail[bone(1, 1)])[0], segd(P, H.piv[bone(1, 2)], H.tail[bone(1, 3)])[0])
    palm = np.minimum.reduce([segd(P, W0 * 0.75 + H.piv[bone(f, 1)] * 0.25, H.piv[bone(f, 1)] + dirs[bone(f, 1)] * 8)[0] for f in range(2, 6)])
    t1 = sm((palm / (palm + thumb) - web[0]) / web[1]) * (1 - sm((own[:, 1:].sum(1) - 0.2) / 0.5)); j = [bone(1, k) for k in (1, 2, 3)]
    t1 = blur(np.maximum(t1, sm((own[:, 0] - 0.55) / 0.4) * sm(((P - H.piv[j[1]]) @ dirs[j[1]] + 4) / 10)), 4)
    T = np.zeros((n, 2 * NB - 1)); T[:, 0] = 1; bend(T, 0, j[0], t1); bend(T, j[0], j[1], joint(j[1], dirs[j[0]], TM)); bend(T, j[1], j[2], joint(j[2], dirs[j[1]], TI)); s = sm(t1 / 0.3)[:, None]; X = T * s
    for i, f in enumerate(range(2, 6)):
        j = [bone(f, k) for k in (1, 2, 3)]; Y = np.zeros_like(X); Y[:, 0] = 1; vol = blur(np.clip(N @ H.pad[j[0]], -0.3, 1), 4)
        bend(Y, 0, j[0], joint(j[0], H.ax, MC, SH * vol)); bend(Y, j[0], j[1], joint(j[1], dirs[j[0]], PI)); bend(Y, j[1], j[2], joint(j[2], dirs[j[1]], DI)); X += Y * phi[:, i:i + 1] * (1 - s)
    bend(X, 0, 1, sm((WR - (P - W0) @ H.ax) / (2 * WR)))
    o = np.argsort(-X, 1)[:, :nb]; w = np.maximum(np.take_along_axis(X, o, 1) - np.sort(X, 1)[:, -nb - 1][:, None] * 0.999, 0); return o, w / w.sum(1, keepdims=True)


def skin(M, P, B, W):
    return np.einsum('nk,nkij,nj->ni', W, M[B][..., :3], P) + np.einsum('nk,nki->ni', W, M[B][..., 3])


def poses(H, C, n=70, seed=4):
    """(kąty 21, obrót przedramienia): losowe w zakresie stawów i gotowe chwyty"""
    r = np.random.default_rng(seed); out = [(q, np.eye(3)) for q in (np.zeros(21), rad(np.array(C.freeposes()['LUZ'], float)))]
    for g in C.grips():
        out.append((np.clip(rad(np.array(g['q'], float)), H.LO, H.HI), np.eye(3)))
    for k in range(n):
        q = r.uniform(H.LO, H.HI); c = r.uniform(0, 1) ** 0.8
        for f in range(4):  # zgięcia palca idą razem
            i = 5 + 4 * f; u = np.clip(c + r.normal(0, 0.16, 3), 0, 1); q[i + 1:i + 4] = H.HI[i + 1:i + 4] * u; q[i] *= 1 - 0.8 * u[0]
        ang = rad([r.uniform(-65, 72), r.uniform(-22, 30)]) if k % 3 == 0 else (0, 0); out.append((q, C.rotv(H.ac * ang[0]) @ C.rotv(H.pn * ang[1])))
    return out


def measure(H, f, qs):
    E = edges(H.F); l0 = np.linalg.norm(H.P[E[:, 0]] - H.P[E[:, 1]], axis=1); ok = l0 > 1.0; r = []
    for q, fo in qs:
        V = f(H.mats(np.eye(3), np.zeros(3), H.joints(q), fo)); k = (np.linalg.norm(V[E[:, 0]] - V[E[:, 1]], axis=1) / l0)[ok]; r.append((k.max(), np.percentile(k, 99), (k > 1.6).mean() * 100))
    r = np.array(r); return 'maks %.2f, średnio maks %.2f, 99%%: %.2f, krawędzi > 1,6: %.2f%%' % (r[:, 0].max(), r[:, 0].mean(), r[:, 1].mean(), r[:, 2].mean())


if __name__ == '__main__':
    import chwyt as C
    H = C.Hand(); PO = poses(H, C, 40, 9); print('w grze   ', measure(H, H.skin, PO))
    for nb in (2, 3, 4):
        B, W = hand_weights(H, nb=nb); print('%d kości  ' % nb, measure(H, lambda M: skin(M, H.P, B, W), PO))
