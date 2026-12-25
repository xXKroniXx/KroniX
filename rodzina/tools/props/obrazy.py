"""Obrazy w rzeźbionych ramach (Poly Haven, CC0; same płótna to dawne malarstwo z domeny publicznej) widziane na wprost.
python3 -I obrazy.py KATALOG_MODELI -> ../../assets/scans/obrazy_{c,n}.jpg: ćwiartki 0 i 2 = rama pozioma, 1 i 3 = pionowa; wypisuje proporcje"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'people')]
import numpy as np
from PIL import Image

import gltf
import rt

SRC, SC = sys.argv[1], os.path.join(HERE, '..', '..', 'assets', 'scans')


def front(name, n=256, ss=4):
    sc = rt.Scene(); ms = gltf.load(f'{SRC}/{name}'); P = np.concatenate([m.P for m in ms]); lo, hi = P.min(0), P.max(0); sc.add(ms); sc = sc.done()
    N = n * ss; x, y = np.meshgrid((np.arange(N) + 0.5) / N, (np.arange(N) + 0.5) / N); pad = 0.004
    o = np.stack([lo[0] - pad + (hi[0] - lo[0] + 2 * pad) * x, hi[1] + pad - (hi[1] - lo[1] + 2 * pad) * y, np.full_like(x, hi[2] + 1)], -1).reshape(-1, 3); d = np.tile([0.0, 0, -1], (len(o), 1))
    aux = {}; c, _ = rt.shade(sc, o, d, [], lambda v: np.ones((len(v), 3)), 4, np.random.default_rng(1), 0, 0.0, aux)
    g = lambda a: a.reshape(n, ss, n, ss, -1).mean((1, 3)); al, nr, hit = g(aux['a']), g(aux['n']), g((np.linalg.norm(aux['n'], axis=1) > 0.5) * 1.0)
    ao = np.clip(g(c) @ [0.3, 0.59, 0.11] / np.maximum(al @ [0.3, 0.59, 0.11], 1e-3), 0.3, 1.05)[..., None]
    return al * ao, nr, hit, (hi[0] - lo[0]) / (hi[1] - lo[1]), g(aux['p'])


out_c, out_n = np.zeros((512, 512, 3)), np.zeros((512, 512, 3))
A = {}
for k, (name, crop) in enumerate((('fancy_picture_frame_01', 0), ('fancy_picture_frame_02', 0), ('fancy_picture_frame_01', 1), ('fancy_picture_frame_02', 1))):
    if (name, 0) not in A:
        A[name, 0] = front(name)
    c, n, h, asp, p = (q.copy() if hasattr(q, 'copy') else q for q in A[name, 0]); print(k, name, 'proporcje %.3f' % asp)
    if crop:  # inny kadr płótna w tej samej ramie
        other = 'fancy_picture_frame_02' if '01' in name else 'fancy_picture_frame_01'
        cv = Image.open(f'{SRC}/{other}/textures/{other}_canvas_diff_1k.jpg').convert('RGB'); w = cv.size[0]
        box = (0.15, 0.42, 0.84, 0.88) if '01' in name else (0.16, 0.22, 0.52, 0.76)
        x0, x1, y0, y1 = (15, 241, 24, 233) if '01' in name else (51, 205, 47, 208)  # wnętrze ramy w ćwiartce 256 px
        im = np.asarray(cv.crop([int(v * w) for v in box]).resize((x1 - x0, y1 - y0), Image.LANCZOS), float) / 255; c[y0:y1, x0:x1] = im ** 2.2 * 0.72
    y, x = k // 2 * 256, k % 2 * 256; c = (c * h + 0.03 * (1 - h)) * 1.35
    out_c[y:y + 256, x:x + 256] = c; out_n[y:y + 256, x:x + 256, :2] = n[..., :2] * 0.5 + 0.5; out_n[y:y + 256, x:x + 256, 2] = np.where(np.abs(p[..., 2] - p[128, 128, 2]) < 0.004, 0.45, 0.42)
Image.fromarray((np.clip(out_c, 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/obrazy_c.jpg', quality=92, subsampling=0)
Image.fromarray((np.clip(out_n, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/obrazy_n.jpg', quality=90, subsampling=0)
