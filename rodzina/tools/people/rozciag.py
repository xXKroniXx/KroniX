"""kontrola krawca: ustawia ręce w kilkunastu pozach (bark z silnika gry) i szuka materiału, który ciągnie się za nimi jak skrzydło,
   oraz skóry, która wychodzi przez materiał na wierzch.
   python3 rozciag.py  (używa KX_CACHE po people.py)"""
import os
import pickle
import sys

import numpy as np
import trimesh

import people as Q
import tailor as T
import silnik_barku as SB
from body import ARM_L, ARM_R, FORE_L, FORE_R, HAND_L, HAND_R, rot_axis


X, Y, Z = np.eye(3)
POZY = {  # obrót ramienia i zgięcie łokcia (lewa ręka; prawa jest odbiciem)
    'zwis': ([], []), 'w bok': ([(Z, 1.57)], []), 'nad głowę': ([(Z, 2.6)], []), 'przed siebie': ([(X, -1.57)], []), 'w górę przodem': ([(X, -2.7)], []), 'do tyłu': ([(X, 0.8)], []),
    'w poprzek': ([(Y, -0.8), (X, -1.4)], [(X, -0.4)]), 'dłoń do głowy': ([(Z, 2.2)], [(X, -2.0)]), 'na biodrze': ([(Z, 0.75), (Y, -0.9)], [(X, -1.5)]), 'celuje': ([(X, -1.45), (Y, -0.5)], [(X, -0.5)]), 'pół w bok': ([(Z, 0.8)], [])}


def poza(o, piv, nazwa):
    """obie ręce w pozie, liczone barkiem z silnika"""
    def obrot(l):
        R = np.eye(3)
        for ax, a in l: R = R @ rot_axis(ax, a)
        return R
    ra, rf = map(obrot, POZY[nazwa]); D = np.diag([-1.0, 1, 1]); L = piv[ARM_L][0] > 0
    T_, fan = SB.poza(piv, {0: (ra, rf), 1: (D @ ra @ D, D @ rf @ D)} if L else {1: (ra, rf), 0: (D @ ra @ D, D @ rf @ D)})
    return SB.skora(o.P, SB.pelne(o), piv, T_, fan)


def sprawdz(nm, o, piv):
    F = o.F[0]; F = F[(o.slot[F] != T.SK).all(1)]; E = np.unique(np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1), axis=0)
    l0 = np.linalg.norm(o.P[E[:, 0]] - o.P[E[:, 1]], axis=1); zle = 0; naj = 0
    for nz in POZY:
        P = poza(o, piv, nz); l = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1)
        bad = (l > 0.050) & (l > 3.0 * l0); zle += int(bad.sum()); naj = max(naj, float(l[bad].max()) if bad.any() else 0)
    return zle, naj


def przebicia(o, piv):
    """udział powierzchni materiału, nad którym (do 0.024) leży skóra, w najgorszej z póz; i środek tego miejsca w pozie wyjściowej"""
    F = o.F[0]; sk = (o.slot[F] == T.SK).all(1); C = F[(o.slot[F] != T.SK).all(1) & (o.slot[F] < 8).all(1)]; zle = (0.0, None, 0)
    reka = np.isin(o.b1, [ARM_L, ARM_R, FORE_L, FORE_R, HAND_L, HAND_R, 26, 29]) | (o.b1 >= 40); rs, rc = reka[F[sk]].sum(1) >= 2, reka[C].sum(1) >= 2  # dłoń przy biodrze to dotyk, nie przebicie
    for nz in POZY:
        P = poza(o, piv, nz); n = np.cross(P[C[:, 1]] - P[C[:, 0]], P[C[:, 2]] - P[C[:, 0]]); A = np.linalg.norm(n, axis=1); n /= np.maximum(A, 1e-12)[:, None]
        c = P[C].mean(1); m = trimesh.Trimesh(P, F[sk], process=False); loc, ir, it = m.ray.intersects_location(c + n * 0.0002, n, multiple_hits=False)
        hit = np.zeros(len(C), bool); d = np.linalg.norm(loc - c[ir], axis=1); front = (m.face_normals[it] * n[ir]).sum(1) > 0.2; hit[ir[(d < 0.024) & front & ((rs[it] == rc[ir]) | (nz in ('w bok', 'nad głowę', 'w górę przodem'))) & (o.P[C[ir, 0], 1] > 0.25)]] = True
        a = float(A[hit].sum() / 2)
        if a > zle[0]:
            zle = (a, o.P[C[hit]].mean(1), nz)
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
