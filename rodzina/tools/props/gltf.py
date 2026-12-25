"""Czytnik glTF (tylko to, czego potrzebują modele Poly Haven, CC0): siatki w układzie świata + tekstury materiałów."""
import json
import os

import numpy as np
from PIL import Image

CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}


def _safe(base, uri):
    p = os.path.realpath(os.path.join(base, uri))
    if not p.startswith(os.path.realpath(base) + os.sep):
        raise ValueError('ścieżka poza katalogiem modelu')
    return p


class Mesh:
    """trójkąty jednego materiału"""
    def __init__(self, P, N, uv, F, mat, name):
        self.P, self.N, self.uv, self.F, self.mat, self.name = P, N, uv, F, mat, name


class Mat:
    def __init__(self, name):
        self.name, self.col, self.nrm, self.arm, self.factor, self.alpha, self.rough, self.metal = name, None, None, None, np.ones(4), False, 1.0, 0.0


def node_matrix(n):
    if 'matrix' in n:
        return np.array(n['matrix'], float).reshape(4, 4).T
    M = np.eye(4)
    if 'scale' in n:
        M = np.diag([*n['scale'], 1.0])
    if 'rotation' in n:
        x, y, z, w = n['rotation']
        R = np.eye(4)
        R[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
        M = R @ M
    if 'translation' in n:
        T = np.eye(4); T[:3, 3] = n['translation']
        M = T @ M
    return M


def load(d):
    """lista Mesh dla modelu z katalogu d (plik m.gltf)"""
    g = json.load(open(os.path.join(d, 'm.gltf')))
    buf = [np.fromfile(_safe(d, b['uri']), np.uint8) for b in g['buffers']]

    def acc(i):
        a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]
        dt, nc = np.dtype(CT[a['componentType']]), NC[a['type']]
        o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        st = v.get('byteStride', dt.itemsize * nc)
        raw = buf[v['buffer']][o:o + st * (a['count'] - 1) + dt.itemsize * nc]
        if st == dt.itemsize * nc:
            r = np.frombuffer(raw.tobytes(), dt).reshape(a['count'], nc)
        else:
            r = np.lib.stride_tricks.as_strided(raw, (a['count'], dt.itemsize * nc), (st, 1)).copy().view(dt).reshape(a['count'], nc)
        r = r.astype(np.float64 if dt.kind == 'f' else np.int64)
        return r / np.iinfo(dt).max if a.get('normalized') else r

    def tex(ref):
        if not ref:
            return None
        return _safe(d, g['images'][g['textures'][ref['index']]['source']]['uri'])
    mats = []
    for m in g.get('materials', []):
        q, p = Mat(m.get('name', '')), m.get('pbrMetallicRoughness', {})
        q.col, q.arm, q.nrm = tex(p.get('baseColorTexture')), tex(p.get('metallicRoughnessTexture')), tex(m.get('normalTexture'))
        q.factor = np.array(p.get('baseColorFactor', [1, 1, 1, 1]), float)
        q.alpha = m.get('alphaMode', 'OPAQUE') != 'OPAQUE'
        q.rough, q.metal = p.get('roughnessFactor', 1.0), p.get('metallicFactor', 1.0)
        mats.append(q)
    out = []

    def walk(i, M):
        n = g['nodes'][i]
        M = M @ node_matrix(n)
        if 'mesh' in n:
            for pr in g['meshes'][n['mesh']]['primitives']:
                at = pr['attributes']
                P = acc(at['POSITION']); N = acc(at['NORMAL']) if 'NORMAL' in at else np.zeros_like(P)
                uv = acc(at['TEXCOORD_0']) if 'TEXCOORD_0' in at else np.zeros((len(P), 2))
                F = acc(pr['indices']).reshape(-1, 3) if 'indices' in pr else np.arange(len(P)).reshape(-1, 3)
                R = M[:3, :3]
                P = P @ R.T + M[:3, 3]
                N = N @ np.linalg.inv(R); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
                if np.linalg.det(R) < 0:
                    F = F[:, ::-1]
                out.append(Mesh(P, N, uv, F.astype(np.int64), mats[pr['material']] if 'material' in pr else Mat(''), n.get('name', '')))
        for c in n.get('children', []):
            walk(c, M)
    for r in g['scenes'][g.get('scene', 0)]['nodes']:
        walk(r, np.eye(4))
    return out


_cache = {}


def image(path, size=None, mode='RGB'):
    k = (path, size, mode)
    if k not in _cache:
        im = Image.open(path)
        im = im.convert(mode)
        if size and im.size != (size, size):
            im = im.resize((size, size), Image.LANCZOS)
        _cache[k] = np.asarray(im, np.float32) / 255
    return _cache[k]


def sample(img, uv):
    """dwuliniowo, z powtarzaniem"""
    h, w = img.shape[:2]
    x, y = uv[:, 0] * w - 0.5, uv[:, 1] * h - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = (x - i)[:, None], (y - j)[:, None]
    q = lambda a, b: img[b % h, a % w].reshape(len(uv), -1)
    return (q(i, j) * (1 - fx) + q(i + 1, j) * fx) * (1 - fy) + (q(i, j + 1) * (1 - fx) + q(i + 1, j + 1) * fx) * fy
