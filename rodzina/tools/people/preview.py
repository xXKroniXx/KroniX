"""Szybki podgląd siatki (rzucanie promieni): python3 preview.py ma tylko pomóc przy pracy nad modelami."""
import numpy as np
import trimesh
from PIL import Image


def render(path, V, F, col, views=((0, 0.46, 1.05, 0.0),), size=(420, 760), normals=None):
    m = trimesh.Trimesh(V, F, process=False)
    ims = []
    for cx, cy, hgt, yaw in views:
        w, h = size
        px = hgt / h
        X, Y = np.meshgrid((np.arange(w) - w / 2) * px, (h / 2 - np.arange(h)) * px)
        c, s = np.cos(yaw), np.sin(yaw)
        o = np.stack([X * c + 2 * s + cx, Y + cy, -X * s + 2 * c], -1).reshape(-1, 3)
        d = np.tile([-s, 0, -c], (len(o), 1)).astype(float)
        loc, ray, tri = m.ray.intersects_location(o, d, multiple_hits=True)
        k = (m.face_normals[tri] * d[ray]).sum(1) < 0  # jak w grze: tylne ściany są niewidoczne
        loc, ray, tri = loc[k], ray[k], tri[k]
        q = np.lexsort(((loc * d[ray]).sum(1), ray)); loc, ray, tri = loc[q], ray[q], tri[q]
        k = np.r_[True, ray[1:] != ray[:-1]] if len(ray) else np.zeros(0, bool)
        loc, ray, tri = loc[k], ray[k], tri[k]
        im = np.full((h * w, 3), 0.30)
        if normals is None:
            n = m.face_normals[tri]
        else:
            b = trimesh.triangles.points_to_barycentric(m.triangles[tri], loc)
            n = (normals[F[tri]] * b[..., None]).sum(1)
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        cc = col[F[tri]].mean(1)
        L1, L2 = np.array([-0.5 * c + 0.6 * s, 0.6, 0.6 * c + 0.5 * s]), np.array([0.8 * c, 0.1, -0.8 * s])
        l = 0.22 + 0.85 * np.clip(n @ (L1 / np.linalg.norm(L1)), 0, 1) + 0.22 * np.clip(n @ (L2 / np.linalg.norm(L2)), 0, 1)
        im[ray] = cc * l[:, None]
        ims.append(im.reshape(h, w, 3))
    Image.fromarray((np.clip(np.concatenate(ims, 1), 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(path, quality=90)
