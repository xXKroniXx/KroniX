"""Skany materiałów z Poly Haven (licencja CC0) -> assets/scans/NAZWA_c.jpg i NAZWA_n.jpg (512x512).

  _c.jpg  kolor z lekko wtopionym cieniem zagłębień (AO)
  _n.jpg  R,G = normalna (OpenGL, Y w górę), B = chropowatość

Uruchamia się tylko przy zmianie listy materiałów (potrzebuje internetu i Pillow + numpy):
  python3 tools/scans.py [katalog-podręczny [NAZWA...]]
Zwykłe budowanie gry korzysta z gotowych plików z assets/scans.
"""
import io
import json
import os
import sys
import urllib.request

import numpy as np
from PIL import Image

N = 512
# nazwa -> obrót o 90 stopni (słoje mają biec wzdłuż u)
SCANS = {
    'asphalt_01': 0, 'asphalt_02': 0, 'concrete_floor_02': 0, 'concrete_floor_worn_001': 0, 'gravel_concrete_03': 0,
    'cobblestone_01': 0, 'red_brick_03': 0, 'brick_wall_001': 0, 'marble_01': 0, 'sandstone_blocks_05': 0,
    'plastered_wall': 0, 'white_stucco': 0, 'grey_plaster': 0, 'roof_slates_03': 0, 'corrugated_iron_02': 0,
    'blue_metal_plate': 0, 'wood_floor': 0, 'herringbone_parquet': 0, 'dark_wood': 0, 'oak_veneer_01': 1,
    'wood_table_001': 1, 'rosewood_veneer1': 1, 'wood_planks_grey': 0, 'brown_leather': 0, 'velour_velvet': 0,
    'dirty_carpet': 0, 'denim_fabric_04': 0, 'poly_wool_herringbone': 0, 'caban': 0, 'rough_linen': 0, 'bark_brown_02': 0,
    'leafy_grass': 0, 'forrest_ground_01': 0, 'dense_sand': 0, 'brown_mud_leaves_01': 0, 'rock_face_03': 0,
    'rocky_trail': 0, 'snow_02': 0,
    'walnut_veneer': 1, 'white_oak_veneer': 1, 'old_wooden_floor_01': 0, 'old_wooden_floor_02': 0, 'old_wood_floor': 0, 'rectangular_parquet': 0,
    'painted_plaster_wall': 0, 'terrazzo_tiles': 0, 'floor_tiles_06': 0,
}
UA = {'User-Agent': 'texture-fetch/1.0'}


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60) as f:
        return f.read()


def load(name, kind, cache):
    p = os.path.join(cache, f'{name}.{kind}.jpg')
    if not os.path.exists(p):
        d = json.loads(get('https://api.polyhaven.com/files/' + name))
        if kind not in d:
            return None
        with open(p, 'wb') as f:
            f.write(get(d[kind]['1k']['jpg']['url']))
    with open(p, 'rb') as f:
        return Image.open(io.BytesIO(f.read())).convert('RGB')


def half(im):
    """dokładne uśrednienie bloków: kafelek dalej się zawija"""
    a = np.asarray(im, np.float32) / 255
    k = a.shape[0] // N
    return a[:N * k, :N * k].reshape(N, k, N, k, 3).mean((1, 3))


def main():
    cache = sys.argv[1] if len(sys.argv) > 1 else 'build/scans'
    out = 'assets/scans'
    os.makedirs(cache, exist_ok=True)
    os.makedirs(out, exist_ok=True)
    total = 0
    for name, rot in SCANS.items():
        if len(sys.argv) > 2 and name not in sys.argv[2:]:
            continue
        c = half(load(name, 'Diffuse', cache))
        n = half(load(name, 'nor_gl', cache)) * 2 - 1
        r = half(load(name, 'Rough', cache))[..., :1]
        ao = load(name, 'AO', cache)
        if ao is not None:
            c = c * (0.45 + 0.55 * half(ao)[..., :1])
        n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-4)
        if rot:  # obrót obrazu w lewo: (x, y) -> (-y, x) także dla wektora
            c, r, n = np.rot90(c), np.rot90(r), np.rot90(n)
            n = np.stack([-n[..., 1], n[..., 0], n[..., 2]], 2)
        nm = np.concatenate([n[..., :2] * 0.5 + 0.5, r], 2)
        for suf, a, q, sub in (('_c', c, 87, 1), ('_n', nm, 88, 0)):
            p = f'{out}/{name}{suf}.jpg'
            Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)).save(p, quality=q, subsampling=sub, optimize=True)
            total += os.path.getsize(p)
    print(len(SCANS), 'materiałów,', total // 1024, 'KB')


if __name__ == '__main__':
    main()
