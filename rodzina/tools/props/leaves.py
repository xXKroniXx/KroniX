"""Karty roślin: gałęzie liściaste, świerkowe i trawy wypalone ze skanów 3D Poly Haven (CC0).
python3 -I leaves.py KATALOG_MODELI -> ../../assets/scans/{lisc,jodla,zielen}_{c,n}.jpg
Kanał B mapy normalnych = 1 - krycie (jak szorstkość w zwykłych skanach)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import numpy as np
from multiprocessing import Pool
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

import gltf
import rt

SRC = sys.argv[1] if len(sys.argv) > 1 else ''
OUT = os.path.join(HERE, '..', '..', 'assets', 'scans')
Q, SS = 256, 4


def comps(m):
    """środek spójnego kawałka (liścia) dla każdego trójkąta"""
    n = len(m.P); F = m.F
    _, w = np.unique(m.P.round(5), axis=0, return_inverse=True); w = w.reshape(-1)
    g = coo_matrix((np.ones(len(F) * 2), (np.r_[w[F[:, 0]], w[F[:, 1]]], np.r_[w[F[:, 1]], w[F[:, 2]]])), shape=(n, n))
    _, lab = connected_components(g, directed=False)
    lt = lab[w[F[:, 0]]]; c = m.P[F].mean(1); k = lt.max() + 1
    cnt = np.maximum(np.bincount(lt, minlength=k), 1)
    return np.stack([np.bincount(lt, c[:, i], k) / cnt for i in range(3)], 1)[lt], lt


def cut(m, keep):
    return gltf.Mesh(m.P, m.N, m.uv, m.F[keep], m.mat, m.name)


def bake(ms, ctr, right, up, half, seed=0, ao_r=0.5, bright=1.0):
    """rzut równoległy: barwa, krycie, normalna w układzie karty"""
    ctr, right, up = (np.array(v, float) for v in (ctr, right, up))
    right /= np.linalg.norm(right); up -= right * up.dot(right); up /= np.linalg.norm(up)
    fw = np.cross(right, up)  # do widza
    sc = rt.Scene().add(ms).done()
    rng = np.random.default_rng(seed)
    W = Q * SS
    x = (np.arange(W) + 0.5) / W * 2 - 1
    X, Y = np.meshgrid(x, -x)
    o = ctr + right * (X.reshape(-1, 1) * half) + up * (Y.reshape(-1, 1) * half) + fw * 20
    d = np.tile(-fw, (len(o), 1))
    q, t, l = sc.first(o, d)
    col, N, _, _, _ = sc.attr(t, l)
    N[(N @ fw) < 0] *= -1
    # zacienienie wewnątrz kępy
    vis = np.zeros(len(q)); K = 10
    lo = l + N * 0.002 + fw * 0.002
    for _ in range(K):
        h = rt.hemi(fw[None] * 0.6 + N * 0.4, rng); h /= np.linalg.norm(h, axis=1, keepdims=True)
        r = sc.m.ray.intersects_first(lo, h) if False else sc.blocked(lo, h)
        vis += ~r
    vis /= K
    im = np.zeros((W * W, 7))
    col = col * (0.55 + 0.45 * vis)[:, None]
    im[q, :3] = col * bright / np.maximum(col.mean(), 1e-3) * 0.105  # średnia jasność prawdziwych liści
    im[q, 3] = 1
    im[q, 4], im[q, 5], im[q, 6] = N @ right, N @ up, N @ fw
    im = im.reshape(Q, SS, Q, SS, 7).mean((1, 3))
    a = im[..., 3:4]
    rgb, nn = im[..., :3] / np.maximum(a, 1e-3), im[..., 4:7] / np.maximum(a, 1e-3)
    e = 5
    a[:e] = a[-e:] = 0; a[:, :e] = a[:, -e:] = 0  # margines, żeby sąsiednie ćwiartki nie przeciekały
    solid = a[..., 0] > 0.35
    i = distance_transform_edt(~solid, return_distances=False, return_indices=True)
    rgb, nn = rgb[i[0], i[1]], nn[i[0], i[1]]
    far = np.clip(distance_transform_edt(~solid) / 8, 0, 1)[..., None]
    rgb = rgb * (1 - far) + rgb[solid].mean(0) * far
    nn[..., :2] *= 1 - far
    return np.clip(rgb, 0, 1), a[..., 0], nn[..., :2] * 0.8


def lisc(k):
    ms = gltf.load(SRC + '/island_tree_02'); leaves = ms[1]; br = ms[2]
    c, lt = comps(leaves); rng = np.random.default_rng(k)
    # końce korony: środek kępy, kierunek „na zewnątrz” (góra karty)
    C = np.array([0.1, 2.35, 0.85])
    D = np.array([[-1.0, 0.5, -0.2], [0.8, 0.75, 0.5], [0.15, 1, -0.5], [-0.35, 0.8, 0.9]])[k]; D /= np.linalg.norm(D)
    s = (c - C) @ D
    tip = C + D * np.percentile(s[np.linalg.norm(np.cross(c - C, D), axis=1) < 0.5], 97)
    R = 0.50
    ctr = tip - D * R * 0.80
    right = np.cross(D, [0.3, 0.1, 1.0]); right /= np.linalg.norm(right); fw = np.cross(right, D)

    def dist(P):  # w głąb bierzemy grubszy plaster, żeby kępa była zwarta
        v = P - ctr; return np.sqrt((v @ right) ** 2 + (v @ D) ** 2 + (v @ fw * 0.42) ** 2) / R
    e = dist(c); pr = rng.random(lt.max() + 1)[lt]
    # postrzępiony brzeg: skupiska liści różnej długości
    ang = np.arctan2((c - ctr) @ D, (c - ctr) @ right)
    rag = 0.10 * np.sin(ang * 5 + k * 2) + 0.07 * np.sin(ang * 9 + k)
    keep = e < 0.76 + rag + 0.22 * pr
    bc = br.P[br.F].mean(1)
    return bake([cut(leaves, keep), cut(br, dist(bc) < 0.74)], ctr, right, D, R * 1.09, k, bright=1.0)


def jodla(k):
    ms = gltf.load(SRC + '/fir_sapling_medium')
    base = 3 * (0 if k < 3 else 1); wood, tw = ms[base], ms[base + 1]
    c = comps(tw)[0]; wc = wood.P[wood.F].mean(1)
    ax = np.array([0.05 if base == 0 else 5.1, 0, 0.0])
    if k == 3:  # czubek z boku
        keep = c[:, 1] > 5.35; kw = wc[:, 1] > 5.35
        top = np.array([np.median(c[keep, 0]), 6.45, np.median(c[keep, 2])])
        return bake([cut(tw, keep), cut(wood, kw)], top, [1, 0, 0], [0, 1, 0], 1.22, k, bright=0.72)
    # gęsty bok: kilka prawdziwych gałęzi z różnych stron pnia obróconych wachlarzem w jedną stronę
    D = np.array([1.0, 0, 0]); tws, ws = [], []
    pc, pw = c - ax, wc - ax; at, aw = np.arctan2(pc[:, 2], pc[:, 0]), np.arctan2(pw[:, 2], pw[:, 0])
    r_ = np.hypot(pc[::16, 0], pc[::16, 2]); at_, cy = at[::16], c[::16, 1]  # do wyboru gałęzi wystarczy co szesnasty trójkąt
    for j, off in enumerate((0, -0.30, 0.30, -0.13, 0.15)):
        best = None
        for a0 in np.linspace(0, 6.28, 40, endpoint=False):
            for y in np.arange(1.2, 3.6, 0.3):
                d = np.abs((at_ - a0 + np.pi) % (2 * np.pi) - np.pi)
                m = (np.abs(cy - y) < 0.30) & (d < 0.30) & (r_ > 0.1)
                w = m.sum() * (1 + 0.6 * np.sin(a0 * 7 + y * 13 + j * 2 + k * 5))  # za każdym razem inna
                if best is None or w > best[0]:
                    best = (w, a0, y)
        _, a0, y = best
        m = (np.abs(c[:, 1] - y) < 0.30) & (np.abs((at - a0 + np.pi) % (2 * np.pi) - np.pi) < 0.30) & (np.hypot(pc[:, 0], pc[:, 2]) > 0.1)
        kw = (np.abs(wc[:, 1] - y) < 0.30) & (np.abs((aw - a0 + np.pi) % (2 * np.pi) - np.pi) < 0.22)
        t = a0 + off; R = np.array([[np.cos(t), 0, np.sin(t)], [0, 1, 0], [-np.sin(t), 0, np.cos(t)]])
        rm = np.percentile(np.hypot(pc[m, 0], pc[m, 2]), 99); f = [1.0, 0.86, 0.86, 0.95, 0.9][j] * 1.6 / rm
        for src, kk, out in ((tw, m, tws), (wood, kw, ws)):
            out.append(gltf.Mesh(((src.P - ax - [0, y, 0]) @ R.T) * f + [0, -0.12 * j, 0], src.N @ R.T, src.uv, src.F[kk], src.mat, ''))
    return bake(tws + ws, D * 0.81, np.cross(D, [0, 1, 0]), D, 0.84, k, bright=0.72)


def zielen(k):
    if k < 2:
        ms = gltf.load(SRC + '/grass_medium_01'); sc = []; rng = np.random.default_rng(k + 5)
        pick = [m for m in ms if any(s in m.name for s in (('large', 'mid', 'tall') if k == 0 else ('tall', 'mid', 'small')))]
        for i in range(16 if k == 0 else 12):
            m = pick[i % len(pick)]; c = (m.P.min(0) + m.P.max(0)) / 2; a = rng.random() * 6.28
            M = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]]) * (0.8 + 0.5 * rng.random())
            P = (m.P - [c[0], 0, c[2]]) @ M.T + [(i / 15 - 0.5) * 0.30 if k == 0 else (i / 11 - 0.5) * 0.24, 0, rng.normal() * 0.05]
            sc.append(gltf.Mesh(P, m.N @ M.T, m.uv, m.F, m.mat, m.name))
        h = 0.165 if k == 0 else 0.185
        return bake(sc, [0, h - 0.012, 0], [1, 0, 0], [0, 1, 0], h, k, bright=1.15)
    if k == 2:
        ms = gltf.load(SRC + '/shrub_04'); return bake(ms, [0.42, 0.095, 0], [1, 0, 0], [0, 1, 0], 0.12, k, bright=1.0)
    ms = gltf.load(SRC + '/shrub_03'); m = ms[0]
    c = (m.P.min(0) + m.P.max(0)) / 2; h = (m.P.max(0) - m.P.min(0))[1] / 2
    return bake([m], c, [1, 0, 0], [0, 1, 0], h * 1.03, k, bright=1.1)


def job(a):
    return globals()[a[0]](a[1])


if __name__ == '__main__':
    names = ('lisc', 'jodla', 'zielen')
    with Pool(4) as p:
        res = p.map(job, [(n, k) for n in names for k in range(4)], 1)
    for i, n in enumerate(names):
        C, M = np.zeros((512, 512, 3)), np.zeros((512, 512, 3))
        for k in range(4):
            rgb, a, nn = res[i * 4 + k]; s = np.s_[(k >> 1) * 256:(k >> 1) * 256 + 256, (k & 1) * 256:(k & 1) * 256 + 256]
            C[s] = rgb ** (1 / 2.2); M[s] = np.dstack([nn * 0.5 + 0.5, 1 - a])
        for q, im in (('c', C), ('n', M)):
            Image.fromarray((im.clip(0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{OUT}/{n}_{q}.jpg', quality=92, subsampling=0)
