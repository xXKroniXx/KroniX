"""kontrola krawca: podnosi ręce w bok i do przodu i szuka materiału, który ciągnie się za nimi jak skrzydło,
   oraz skóry, która wychodzi przez materiał na wierzch.
   python3 rozciag.py  (używa KX_CACHE po people.py)"""
import os
import pickle
import sys

import numpy as np
import trimesh

import people as Q
import tailor as T
from body import ARM_L, ARM_R, FORE_L, FORE_R, HAND_L, HAND_R


def poza(o, piv, kat, os_):
    """obrót całych rąk w barkach (dłonie i palce jak przedramię)"""
    n = len(o.P); P = np.zeros((n, 3)); H = np.c_[o.P, np.ones(n)]; NB = 24; M = np.tile(np.eye(4), (NB, 1, 1))
    for s, bones in ((1, (ARM_L, FORE_L, HAND_L)), (-1, (ARM_R, FORE_R, HAND_R))):
        p = piv[bones[0]]; a = kat * (s if os_ == 2 else 1); a = a if (os_ == 2) else -kat
        a *= np.sign(p[0]) * s if os_ == 2 else 1
        c, d = np.cos(a), np.sin(a); R = np.eye(4)
        R[:3, :3] = [[c, -d, 0], [d, c, 0], [0, 0, 1]] if os_ == 2 else [[1, 0, 0], [0, c, -d], [0, d, c]]
        A = np.eye(4); A[:3, 3] = -p; B = np.eye(4); B[:3, 3] = p
        for b in bones:
            M[b] = B @ R @ A
    B_ = np.stack([o.b1, o.b2, o.b3, o.b4], 1).astype(int); w = np.stack([1 - o.w2 - o.w3 - o.w4, o.w2, o.w3, o.w4], 1)
    left = o.P[:, 0] * piv[ARM_L][0] > 0
    B_ = np.where(B_ >= NB, np.where(left, HAND_L, HAND_R)[:, None], B_)
    for k in range(4):
        P += w[:, k:k + 1] * np.einsum('nij,nj->ni', M[B_[:, k]], H)[:, :3]
    return P


def sprawdz(nm, o, piv):
    F = o.F[0]; F = F[(o.slot[F] != T.SK).all(1)]; E = np.unique(np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1), axis=0)
    l0 = np.linalg.norm(o.P[E[:, 0]] - o.P[E[:, 1]], axis=1); zle = 0; naj = 0
    for kat, os_ in ((1.6, 2), (1.8, 0)):
        P = poza(o, piv, kat, os_); l = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1)
        bad = (l > 0.050) & (l > 3.0 * l0); zle += int(bad.sum()); naj = max(naj, float(l[bad].max()) if bad.any() else 0)
    return zle, naj


def przebicia(o, piv):
    """udział powierzchni materiału, nad którym (do 0.024) leży skóra, w najgorszej z póz; i środek tego miejsca w pozie wyjściowej"""
    F = o.F[0]; sk = (o.slot[F] == T.SK).all(1); C = F[(o.slot[F] != T.SK).all(1) & (o.slot[F] < 8).all(1)]; zle = (0.0, None, 0)
    reka = np.isin(o.b1, [ARM_L, ARM_R, FORE_L, FORE_R, HAND_L, HAND_R]) | (o.b1 >= 24); rs, rc = reka[F[sk]].sum(1) >= 2, reka[C].sum(1) >= 2  # dłoń przy biodrze to dotyk, nie przebicie
    for kat, os_ in ((0.0, 2), (0.8, 2), (1.6, 2), (0.9, 0), (1.8, 0)):
        P = poza(o, piv, kat, os_); n = np.cross(P[C[:, 1]] - P[C[:, 0]], P[C[:, 2]] - P[C[:, 0]]); A = np.linalg.norm(n, axis=1); n /= np.maximum(A, 1e-12)[:, None]
        c = P[C].mean(1); m = trimesh.Trimesh(P, F[sk], process=False); loc, ir, it = m.ray.intersects_location(c + n * 0.0002, n, multiple_hits=False)
        hit = np.zeros(len(C), bool); d = np.linalg.norm(loc - c[ir], axis=1); front = (m.face_normals[it] * n[ir]).sum(1) > 0.2; hit[ir[(d < 0.024) & front & ((rs[it] == rc[ir]) | (kat > 1.2)) & (o.P[C[ir, 0], 1] > 0.25)]] = True
        a = float(A[hit].sum() / 2)
        if a > zle[0]:
            zle = (a, o.P[C[hit]].mean(1), (kat, os_))
    return zle


if __name__ == '__main__':
    razem = skora = 0; widziane = set()
    for nm, a in Q.CAST.items():
        if 'fit' not in a or isinstance(a['fit'], str):
            continue
        k = (a['body'], Q.fit_key(a))
        if k in widziane:
            continue
        widziane.add(k)
        o, piv = Q.job_outfit(a); z, n = sprawdz(nm, o, piv); p, gdzie, poz = przebicia(o, piv); razem += z > 0; skora += p > 2e-4
        if z or p > 2e-4 or len(sys.argv) > 1:
            print('%-14s %-10s rozciągniętych krawędzi %5d, najdłuższa %.3f; skóra na wierzchu %.5f %s %s' % (nm, a['fit'][0].__name__, z, n, p, poz, '' if gdzie is None else np.round(np.median(np.abs(gdzie), 0), 3)))
    print('ruch rąk: %d strojów z %d ciągnie się za ręką, w %d wychodzi skóra' % (razem, len(widziane), skora))
