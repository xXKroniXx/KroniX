"""bark z silnika (engine/anim/kx_skel.c) dla narzędzi: ta sama matematyka co w grze, więc podgląd i pomiar rozciągania mówią prawdę o grze"""
import ctypes as C
import functools
import os
import subprocess

import numpy as np

from body import ARM_L, ARM_R, CHEST, CLAV_L, CLAV_R, FORE_L, FORE_R, HAND_L, HAND_R, NECK

HERE = os.path.dirname(os.path.abspath(__file__)); ENG = os.path.join(HERE, '../../../engine'); FAN = 5
REKA = ((CHEST, ARM_L, FORE_L, HAND_L, NECK), (CHEST, ARM_R, FORE_R, HAND_R, NECK)); CLAV = (CLAV_L, CLAV_R)


class Kosci(C.Structure): _fields_ = [(n, C.c_int) for n in ('chest', 'arm', 'fore', 'hand', 'neck')]


@functools.lru_cache(None)
def lib():
    src = [os.path.join(ENG, f) for f in ('anim/kx_skel.c', 'anim/kx_anim.c', 'anim/kx_board.c', 'gfx/mesh.c')]; d = os.environ.get('KX_CACHE') or '/tmp'; so = os.path.join(d, 'kx_skel_%d.so' % int(max(os.path.getmtime(f) for f in src)))
    if not os.path.exists(so):
        open(so + '.map', 'w').write('{ global: kxsk_*; local: *; };')  # reszta siatek i rysowanie odpada przy łączeniu
        subprocess.check_call(['gcc', '-std=gnu99', '-O2', '-w', '-shared', '-fPIC', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Wl,--version-script=' + so + '.map', *['-I' + os.path.join(ENG, x) for x in ('', 'gfx', 'core', 'anim')], *src, '-lm', '-o', so])
    return C.CDLL(so)


def poza(piv, R, plane=True):
    """R: {numer ręki 0/1: (obrót ramienia, obrót przedramienia względem ramienia)}, układ klatki. Zwraca macierze 24 + 4 (obojczyki pod 24 i 27) i wachlarze [2][5]"""
    M = np.tile(np.eye(4), (24, 1, 1)); p = np.asarray(piv, float)
    at = lambda r, a, b: np.block([[r, (b - r @ a)[:, None]], [np.zeros((1, 3)), np.ones((1, 1))]])
    for k, (ra, rf) in R.items():
        _, a, f, h, _ = REKA[k]; M[a] = at(ra, p[a], p[a]); e = (M[a] @ np.r_[p[f], 1])[:3]; M[f] = at(ra @ rf, p[f], e); w = (M[f] @ np.r_[p[h], 1])[:3]; M[h] = at(ra @ rf, p[h], w)
    B = np.ascontiguousarray(M.transpose(0, 2, 1), np.float32); P = np.ascontiguousarray(p, np.float32); V = lambda a: a.ctypes.data_as(C.c_void_p); L = lib(); cl = np.zeros((2, 4, 4), np.float32); fan = np.zeros((2, FAN, 4, 4), np.float32)
    for k in (0, 1):
        q = Kosci(*REKA[k]); L.kxsk_shoulder_fk(V(B), V(P), q)
        if plane: L.kxsk_arm_plane(V(B), V(P), q)
        L.kxsk_shoulder_skin(V(B), V(P), q, V(cl[k]), V(fan[k]))
    T = np.tile(np.eye(4), (28, 1, 1)); T[:24] = B.transpose(0, 2, 1); T[CLAV_L], T[CLAV_R] = cl[0].T, cl[1].T
    return T, fan.transpose(0, 1, 3, 2).astype(float)


def skora(P, S, piv, T, fan):
    """S: wagi 28 kolumn; to samo rozłożenie co kxsk_shoulder_weights"""
    H = np.c_[P, np.ones(len(P))]; S = S.copy(); ak = [S[:, REKA[k][1]] + S[:, CLAV[k]] for k in (0, 1)]; al = ak[0] + ak[1]; ch = S[:, CHEST].copy(); S[al > 0, CHEST] = 0; out = np.zeros((len(P), 3))
    X = lambda m: (H @ m.T)[:, :3]
    for k in (0, 1):
        a, f = REKA[k][1:3]; wa, wc = S[:, a].copy(), S[:, CLAV[k]].copy(); S[:, a] = S[:, CLAV[k]] = 0; c = np.where(al > 0, ch * ak[k] / np.maximum(al, 1e-12), 0); s = c + wa + wc
        x = 4 * wa / np.maximum(s, 1e-12); i = np.minimum(x.astype(int), 3); t = x - i; r = c / np.maximum(c + wc, 1e-12); d = piv[f] - piv[a]; u = np.clip((P - piv[a]) @ d / (d @ d), 0, 1)
        F = [X(m) for m in fan[k]]; v = u / 0.45; z = (u - 0.45) / 0.55; up = np.where((u < 0.45)[:, None], F[3] * (1 - v)[:, None] + F[4] * v[:, None], F[4] * (1 - z)[:, None] + X(T[a]) * z[:, None])
        N = np.stack([X(T[CHEST]) * r[:, None] + X(T[CLAV[k]]) * (1 - r)[:, None], F[0], F[1], F[2], up]); q = np.arange(len(P)); out += (N[i, q] * (1 - t)[:, None] + N[i + 1, q] * t[:, None]) * s[:, None]
    for b in range(24):
        w = S[:, b]
        if w.any(): out += X(T[b]) * w[:, None]
    return out


def pelne(o):
    """wagi 28 kolumn z zapisanych czterech kości; palce i nadgarstek liczą się jak dłoń"""
    n = len(o.P); S = np.zeros((n, 28)); left = o.P[:, 0] > 0
    for b, w in ((o.b1, 1 - o.w2 - o.w3 - o.w4), (o.b2, o.w2), (o.b3, o.w3), (o.b4, o.w4)):
        b = np.asarray(b, int); b = np.where((b >= 40) | ((b >= 24) & (b != CLAV_L) & (b != CLAV_R)), np.where(left, HAND_L, HAND_R), b); np.add.at(S, (np.arange(n), b), np.where(w > 0, w, 0))
    return S
