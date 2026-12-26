"""Kości palców dla całej postaci. Numery jak w src/assets.h: 0-23 ciało, 24-35 półobroty dużych stawów, 36-39 skręt przedramion,
40-69 lewa dłoń (15 kości i 15 półobrotów stawów), 70-99 prawa. Opis dłoni (stawy, osie, spoczynek) jest osobny dla każdej budowy ciała."""
import functools
import os
import struct
import sys

import numpy as np
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'props')]
from body import base, FORE_L, FORE_R, HAND_L, HAND_R

HALF, FING_L, FING_R = 24, 40, 70
HALF_HAND = (HALF + 2, HALF + 5)


@functools.lru_cache(None)
def hand(build):
    import chwyt
    H = chwyt.Hand(build); P = base()[0][:13380]; d, i = cKDTree(P * [-1, 1, 1]).query(P[H.ids]); assert d.max() < 1e-4, 'siatka nie jest symetryczna'
    d = H.g0.P[i] * [-1, 1, 1] - H.g0.P[H.ids]; assert np.abs(d).max() < 1.5e-3, 'lewa dłoń inna niż prawa: %.4f' % np.abs(d).max()
    H.left = i; return H


def ids33(left):
    f = FING_L if left else FING_R; o = np.zeros(33, int); o[0] = HAND_L if left else HAND_R; o[1] = FORE_L if left else FORE_R; o[17] = HALF_HAND[0 if left else 1]
    for b in range(2, 17):
        o[b] = f + b - 2; o[17 + b - 1] = f + 15 + b - 2
    return o


def skin4(build, idx, top2):
    """wagi czterech kości dla wierzchołków ciała idx: dłonie według skora.py, reszta jak była"""
    H = hand(build); n = len(idx); B = np.zeros((n, 4), int); W = np.zeros((n, 4)); B[:, 0], B[:, 1] = top2[0], top2[1]; W[:, 1] = top2[2]; W[:, 0] = 1 - top2[2]
    pos = np.full(20000, -1); pos[idx] = np.arange(n)
    for left in (1, 0):
        at = pos[H.left if left else H.ids]; ok = at >= 0; B[at[ok]] = ids33(left)[H.B4[ok]]; W[at[ok]] = H.W4[ok]
        # przedramię tuż za dłonią: ten sam przebieg nadgarstka, bez uskoku na granicy
        fo, ha = (FORE_L, HAND_L) if left else (FORE_R, HAND_R); r = np.setdiff1d(np.flatnonzero(((B[:, 0] == fo) & (B[:, 1] == ha)) | ((B[:, 0] == ha) & (B[:, 1] == fo))), at[ok])
        B[r] = [fo, 0, 0, 0]; W[r] = [1, 0, 0, 0]
    return B, W


def rig_bytes(build):
    """dłoń w układzie chwytu (prawa: środek pięści w zerze, palce ku -z, kciuk ku +y, wnętrze ku -x), jednostki ciała; kąty: 0 = palec prosty"""
    H = hand(build); f = lambda a: np.asarray(a, '<f4').tobytes(); k = 1 / 1900.0
    return f(H.gc) + f(H.piv * k) + f(H.tail * k) + f(H.fa) + f(H.ax) + f(H.ac) + f(H.pn) + f(H.pad[2]) + f(H.elb * k) + f(H.rest21) + f(H.rb * k * H.size) + f(H.palm * k)
