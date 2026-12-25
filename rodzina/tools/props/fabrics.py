"""Tapety, dywan i boazeria z tkanin i drewna Poly Haven (CC0).
python3 -I fabrics.py KATALOG_TEKSTUR -> ../../assets/scans/{tapeta_cz,tapeta_zi,dywan,boazeria}_{c,n}.jpg"""
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SRC, SC = sys.argv[1], os.path.join(HERE, '..', '..', 'assets', 'scans')


def load(n, m, size=1024):
    return np.asarray(Image.open(f'{SRC}/{n}.{m}.jpg').convert('RGB').resize((size, size), Image.LANCZOS), float) / 255


def rgb(h):
    return (np.array([h >> 16 & 255, h >> 8 & 255, h & 255]) / 255) ** 2.2


def blur(a, r):
    """rozmycie z zawijaniem (kafel musi się powtarzać)"""
    f = np.fft.fftfreq(a.shape[0]); g = np.exp(-2 * (np.pi * r) ** 2 * (f[:, None] ** 2 + f[None] ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(a, axes=(0, 1)) * (g if a.ndim == 2 else g[..., None]), axes=(0, 1)))


def noise(n, r, seed):
    a = blur(np.random.default_rng(seed).normal(size=(n, n)), r); return a / a.std()


def save(name, col, h, k, rough, extra=None):
    """h: wysokość 0..1 (siła k), extra: normalne skanu (xy)"""
    gx, gy = (np.roll(h, 1, 1) - np.roll(h, -1, 1)) * k, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k
    if extra is not None:
        gx, gy = gx + extra[..., 0], gy + extra[..., 1]
    l = np.maximum(np.hypot(gx, gy) / 0.8, 1); n = np.stack([gx / l * 0.5 + 0.5, gy / l * 0.5 + 0.5, np.broadcast_to(rough, h.shape)], -1)
    hf = lambda a: a.reshape(512, 2, 512, 2, -1).mean((1, 3))
    Image.fromarray((np.clip(hf(col), 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/{name}_c.jpg', quality=90, subsampling=0)
    Image.fromarray((np.clip(hf(n), 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/{name}_n.jpg', quality=88, subsampling=0)


def main():
    f = np.rot90(load('floral_jacquard', 'Diffuse')).copy(); l = f.mean(2); l = l / blur(l, 60); m = blur(l, 1.6); lo, hi = np.percentile(m, (12, 88)); m = np.clip((m - lo) / (hi - lo), 0, 1); m = m * m * (3 - 2 * m)
    weave = np.clip(l / blur(l, 3) - 1, -0.3, 0.3); age = 1 + 0.045 * noise(1024, 70, 1) + 0.03 * noise(1024, 9, 2); fine = 1 + 0.03 * np.random.default_rng(5).normal(size=l.shape)
    # adamaszek: matowe tło, figura z lekkim połyskiem
    c = rgb(0x6A2422) * (1 - m[..., None]) + rgb(0x9A5A44) * m[..., None]; save('tapeta_cz', c * (age * fine)[..., None], m, 0.9, 0.78 - 0.26 * m)
    # paski: co drugi z wzorem, między nimi cienka złota nitka
    x = np.arange(1024) / 1024 * 4 % 1; st = ((x > 0.5) * 1.0)[None]; e = np.abs(((x * 2) % 1) - 0.0); e = np.minimum(e, 1 - e); th = np.exp(-(e / 0.018) ** 2)[None]
    c = (rgb(0x55664E) * (1 - st[..., None]) + rgb(0x74846A) * st[..., None]) * (1 + 0.42 * (m * st)[..., None]) * (1 - th[..., None]) + rgb(0xB89A58) * th[..., None]
    save('tapeta_zi', c * (age * fine)[..., None], m * st, 0.8, 0.80 - 0.22 * m * st - 0.2 * th)
    # dywan: arabeska ton w ton (głębsza czerwień, ledwie widoczny obrys), runo ze skanu
    g = load('dirty_carpet', 'Diffuse') if os.path.exists(f'{SRC}/dirty_carpet.Diffuse.jpg') else np.ones((1024, 1024, 3)) * 0.5
    d = g.mean(2); d = np.clip(d / blur(d, 20), 0.6, 1.4); b = blur(m, 2.2); ed = np.hypot(np.gradient(b, axis=0), np.gradient(b, axis=1)); ed = np.clip(ed / np.percentile(ed, 93), 0, 1) ** 1.6
    big = np.clip(noise(1024, 26, 7) * 0.5 + 0.5, 0, 1)
    c = rgb(0x6A2422) * (1 - m[..., None]) + (rgb(0x521A1E) * (1 - big[..., None]) + rgb(0x58201C) * big[..., None]) * m[..., None]; c = c * (1 - 0.12 * ed[..., None]) + rgb(0x8A5A40) * 0.12 * ed[..., None]
    knot = 1 + 0.16 * np.sign(np.sin(np.arange(1024) * np.pi / 4))[None] * np.sign(np.sin(np.arange(1024) * np.pi / 4))[:, None] * 0.5
    save('dywan', c * (d * knot * (1 + 0.10 * noise(1024, 1.2, 9)) * age)[..., None], blur(d, 1) + 0.15 * m, 2.2, 0.95)
    # boazeria: wysokie płyciny (skan obrócony), pięć na szerokość kafla
    p, n, r = (np.rot90(load('wooden_panels', k)).copy() for k in ('Diffuse', 'nor_gl', 'Rough')); q = n[..., :2] * 2 - 1; q = np.stack([-q[..., 1], q[..., 0]], -1)
    a = p ** 2.2; a = a / a.mean((0, 1)) * rgb(0x5A3420); save('boazeria', a, np.zeros((1024, 1024)), 0, np.clip(r[..., 0] * 0.9, 0.25, 0.7), q)


main()
