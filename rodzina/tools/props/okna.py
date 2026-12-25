"""Okna mieszkań i biur: zasłony, rolety i pokój w głębi, wypalone śledzeniem promieni (światło dzienne albo lampa w środku); osobno 3 ramy ze szprosami.
python3 -I okna.py KATALOG_MODELI [podglad] [numery...] -> ../../assets/scans/okno_NN_{c,n}.jpg (0..4 dzień, 5..9 te same okna z zapaloną lampą), rama_N_{c,n}.jpg"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'people')]
import numpy as np
from multiprocessing import Pool
from PIL import Image

import gltf
import rt
from windows import SC, SRC, Win, ball, box, lathe, mat, rgb

W, H, DEP = 0.92, 1.50, 1.12  # okno w metrach; DEP = zakres głębi zapisany w mapie (dalej ruch jest już niezauważalny)


def sheet(x0, x1, y0, y1, z, amp, folds, m, seed=0, pinch=None, hem=0.0):
    """tkanina w fałdach; pinch = (wysokość 0..1, siła, strona -1/1): zebrana taśmą do boku"""
    nx, ny = 300, 60; q = np.linspace(0, 1, nx); t = np.linspace(0, 1, ny); Q, T = np.meshgrid(q, t); X = x0 + (x1 - x0) * Q
    if pinch:
        g = np.exp(-((T - pinch[0]) / 0.30) ** 2) * pinch[1] + 0.12 * (1 - T); e = x0 if pinch[2] < 0 else x1; X = e + (X - e) * (1 - g)
    ph = Q * folds * 6.2832 + 0.9 * np.sin(Q * 9 + seed) + 0.3 * np.sin(T * 4 + Q * 5); Z = z + amp * np.sin(ph) * (0.6 + 0.5 * T) + amp * 0.3 * np.sin(ph * 2.3 + seed)
    Y = y1 + (y0 + hem * np.sin(ph) - y1) * T; P = np.stack([X, Y, Z], -1); dx, dy = np.gradient(P, axis=1), np.gradient(P, axis=0); N = np.cross(dy, dx); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9)
    i, j = np.meshgrid(np.arange(ny - 1), np.arange(nx - 1), indexing='ij'); k = (i * nx + j).ravel()
    return [gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.stack([Q * folds * 0.35, T * 2], -1).reshape(-1, 2), np.r_[np.c_[k, k + nx, k + nx + 1], np.c_[k, k + nx + 1, k + 1]], m, 'tk')]


def frame(sc, cols, rows, paint):
    """okno gilotynowe: ościeżnica, dwa skrzydła, szprosy (cols x rows na skrzydło)"""
    b = lambda x0, y0, x1, y1, z0=-0.05, z1=0.0: sc.add(box(x0, y0, z0, x1, y1, z1, m, 3)); m = mat(paint, 0.5); w = W / 2; j, s = 0.032, 0.040
    b(-w, 0, -w + j, H); b(w - j, 0, w, H); b(-w, H - j, w, H); b(-w, 0, w, j)
    for y0, y1, z in ((H / 2 - 0.018, H - j, -0.014), (j, H / 2 + 0.018, -0.032)):
        b(-w + j, y0, -w + j + s, y1, -0.05, z); b(w - j - s, y0, w - j, y1, -0.05, z); b(-w + j, y1 - s, w - j, y1, -0.05, z); b(-w + j, y0, w - j, y0 + s * (1.5 if y0 < 0.1 else 0.9), -0.05, z)
        for k in range(1, cols):
            x = -w + j + s + (2 * w - 2 * j - 2 * s) * k / cols; b(x - 0.009, y0, x + 0.009, y1, -0.045, z - 0.004)
        for k in range(1, rows):
            y = y0 + s + (y1 - y0 - 2 * s) * k / rows; b(-w + j, y - 0.009, w - j, y + 0.009, -0.045, z - 0.004)


def room(w, wall, seed, lit):
    """pokój za oknem: parapet 75 cm nad podłogą"""
    y0, y1, zb, x = -0.75, 1.95, -3.0, 1.75
    w.add(box(-x, y0 - 0.05, zb, x, y0, -0.05, mat((0.9, 0.75, 0.6), 0.5, scan='herringbone_parquet'), 1)); w.add(box(-x, y1, zb, x, y1 + 0.05, -0.05, mat(rgb(0xD8D0C0), 0.9)))
    p = mat((1, 1, 1), 0.8, scan=wall)
    w.add(box(-x, y0, zb - 0.05, x, y1, zb, p, 0.8)); w.add(box(-x - 0.05, y0, zb, -x, y1, 0, p, 0.8)); w.add(box(x, y0, zb, x + 0.05, y1, 0, p, 0.8))
    for a, b in ((-x, -W / 2), (W / 2, x)):
        w.add(box(a, y0, -0.12, b, y1, -0.06, p, 0.8))
    w.add(box(-x, y0, -0.12, x, 0, -0.06, p)); w.add(box(-x, H, -0.12, x, y1, -0.06, p)); w.add(box(-W / 2 - 0.05, -0.03, -0.24, W / 2 + 0.05, 0.0, -0.05, mat(rgb(0xD8D0BC), 0.5)))
    w.add(box(-x, y0, zb, x, y0 + 0.16, zb + 0.02, mat(rgb(0x4A2A18), 0.4)))


def lamp(w, x, z, lit, y1=1.95, drop=0.62):
    """lampa sufitowa z mlecznym kloszem"""
    q = ball(0.15, 0.105, 0.15, mat((0.95, 0.90, 0.80), 0.3), 22); w.add(q, x, y1 - drop, z); w.add(lathe([(0.006, 0), (0.006, drop - 0.2)], mat(rgb(0xB08840), 0.3, 1), 8), x, y1 - drop + 0.2, z); w.add(lathe([(0.06, 0), (0.03, 0.04), (0.001, 0.045)], mat(rgb(0xB08840), 0.3, 1), 20), x, y1 - drop + 0.19, z)
    return np.array([x, y1 - drop + 0.1, z])


# każde okno: pokój, a potem lista tkanin (siatka, krycie, prześwit)
def okno(i, lit):
    w = Win.__new__(Win); w.sc, w.rng = rt.Scene(), np.random.default_rng(i); k = i % 5
    room(w, ['tapeta_cz', 'tapeta_zi', 'white_stucco', 'grey_plaster', 'tapeta_zi'][k], i, lit); L = lamp(w, [0.15, -0.35, 0.10, -0.2, 0.25][k], -1.55, lit, drop=[0.62, 0.50, 0.66, 0.40, 0.70][k])
    white, dark, brown = rgb(0xD8D2C2), rgb(0x2A322C), rgb(0x5A3A24); cl = []
    if k == 0:  # firana i ciężkie zasłony po bokach
        w.put('GothicCabinet_01', 0.75, -2.7, -0.75, h=1.9); w.put('fancy_picture_frame_01', -0.45, -2.96, 0.35, h=0.7)
        cl = [(sheet(-0.47, 0.47, 0.02, 1.50, -0.13, 0.020, 11, mat(rgb(0xE8E2D2), 0.95), 1), 0.50, 0.9), (sheet(-0.50, -0.08, 0.0, 1.50, -0.20, 0.022, 6, mat(rgb(0x7A2A24), 0.9), 2, (0.62, 0.62, -1)), 1, 0.2), (sheet(0.08, 0.50, 0.0, 1.50, -0.20, 0.022, 6, mat(rgb(0x7A2A24), 0.9), 3, (0.62, 0.62, 1)), 1, 0.2)]
    elif k == 1:  # roleta do połowy
        w.put('ArmChair_01', 0.35, -1.6, -0.75, 0.4, s=1.0); w.put('hanging_picture_frame_01', -0.2, -2.96, 0.5, h=0.6)
        m = mat(rgb(0xC0A878), 0.9); cl = [(box(-0.43, 0.70, -0.105, 0.43, 1.50, -0.10, m) + box(-0.43, 0.685, -0.112, 0.43, 0.712, -0.094, mat(rgb(0x8A6A40), 0.7)) + lathe([(0.0025, 0.52), (0.0025, 0.69)], mat(rgb(0xD8D0B8), 0.9), 6) + ball(0.012, 0.012, 0.012, mat(rgb(0xD8D0B8), 0.6), 8), 1, 0.55)]
        for g in cl[0][0][-2:]:
            g.P = g.P + [0, 0.50 if g.P[:, 1].max() < 0.1 else 0, -0.10]
    elif k == 2:  # kuchnia: zazdrostka do połowy, roślina i dzbanek na parapecie
        w.put('vintage_cabinet_01', 0.2, -2.7, -0.75, h=1.8); w.put('potted_plant_04', -0.24, -0.17, 0.0, h=0.30); w.put('jug_01', 0.20, -0.16, 0.0, h=0.20)
        cl = [(sheet(-0.45, 0.45, 0.16, 0.76, -0.26, 0.018, 12, mat(rgb(0xF0ECE0), 0.95), 4, None, 0.006), 0.62, 0.9), (sheet(-0.46, 0.46, 1.24, 1.50, -0.12, 0.013, 12, mat(rgb(0xC86A50), 0.95), 5, None, 0.010), 1, 0.5)]
    elif k == 3:  # biuro: żaluzje
        w.put('wooden_bookshelf_worn', -0.6, -2.7, -0.75, h=2.0); m = mat(rgb(0xB8AE94), 0.5); q = []; y = 0.34
        while y < 1.47:
            g = box(-0.43, -0.001, -0.022, 0.43, 0.001, 0.022, m)[0]; a = 0.62; c, s = np.cos(a), np.sin(a); R = np.array([[1, 0, 0], [0, c, -s], [0, s, c]]); g.P = g.P @ R.T + [0, y, -0.12]; g.N = g.N @ R.T; q.append(g); y += 0.036
        for x in (-0.28, 0.28):
            q += box(x - 0.008, 0.32, -0.150, x + 0.008, 1.5, -0.147, mat(rgb(0x8A7A58), 0.9)) + box(x - 0.004, 0.32, -0.093, x + 0.004, 1.5, -0.091, mat(rgb(0x8A7A58), 0.9))
        cl = [(q + box(-0.43, 0.30, -0.14, 0.43, 0.325, -0.10, m), 1, 0.25)]
    else:  # rozsunięte zasłony, widać pokój
        w.put('Sofa_01', -0.2, -2.3, -0.75, 0, s=1.0); w.put('fancy_picture_frame_02', 0.0, -2.96, 0.45, h=0.75); w.put('vintage_grandfather_clock_01', 1.2, -2.75, -0.75, h=2.0); w.put('ceramic_vase_01', 0.26, -0.15, 0.0, h=0.27)
        cl = [(sheet(-0.52, -0.16, 0.0, 1.50, -0.17, 0.022, 6, mat(rgb(0x4A5E48), 0.9), 6, (0.62, 0.40, -1)), 1, 0.25), (sheet(0.16, 0.52, 0.0, 1.50, -0.17, 0.022, 6, mat(rgb(0x4A5E48), 0.9), 7, (0.62, 0.40, 1)), 1, 0.25)]
    w.lights = [(tuple(L + [0, -0.16, 0]), 0.10, np.array([1.0, 0.72, 0.42]) * 7.5)] if lit else [((0, 1.0, -0.7), 0.4, np.array([0.8, 0.9, 1.0]) * 2.6)]
    return w, cl, L


def trace(sc, lights, n, passes, seed, amb):
    rng = np.random.default_rng(seed); acc = {k: np.zeros((n * n, 3)) for k in 'can'}; eye = np.array([0, H * 0.611, 2.0 * H])
    sky = lambda d: np.where(d[:, 2:3] > 0, amb * (0.75 + 0.5 * np.abs(d[:, 1:2])), 0.0)
    for i in range(passes + 1):
        j = rng.random((n, n, 2)) if i else np.full((n, n, 2), 0.5)
        X = ((np.arange(n)[None] + j[..., 0]) / n - 0.5) * W; Y = (1 - (np.arange(n)[:, None] + j[..., 1]) / n) * H
        d = np.stack([X, Y, np.zeros_like(X)], -1).reshape(-1, 3) - eye; o = eye + d * 0.999; d /= np.linalg.norm(d, axis=1, keepdims=True); aux = {}
        c, _ = rt.shade(sc, o, d, lights, sky, 1, rng, 1, 0.0, aux)
        if i == 0:
            z = -aux['p'][:, 2].reshape(n, n); continue
        acc['c'] += np.minimum(c, 6); acc['a'] += aux['a']; acc['n'] += aux['n']
    c, a, nn = (acc[k].reshape(n, n, 3) / passes for k in 'can')
    return rt.denoise(c, a, nn, np.clip(z / 3, 0, 1)), a, z


def job(a):
    i, n, ps = a
    try:
        lit = i >= 5; w, cl, L = okno(i, lit); w.sc.room = 1; amb = np.array([0.92, 0.96, 1.0]) * (0.10 if lit else 1.05)
        c, al, z = trace(w.sc.done(), w.lights, n, ps, i, amb); g = np.clip(np.array([1.0, 0.86, 0.66]), 0, 1)
        if lit:  # klosz świeci
            pl = np.array([0, H * 0.611, 2 * H]); t = pl[2] / (pl[2] - L[2]); px, py = L[0] * t, pl[1] + (L[1] - pl[1]) * t
            X, Y = np.meshgrid((np.arange(n) + 0.5) / n * W - W / 2, H - (np.arange(n) + 0.5) / n * H); r = np.hypot(X - px, Y - py); k = np.clip((0.15 * t - r) / 0.012, 0, 1) * (np.abs(z + L[2]) < 0.2)
            c = c * (1 - k[..., None]) + g * 2.6 * k[..., None]; c = c + g * 0.10 * np.exp(-(r / 0.16) ** 2)[..., None]
        for ms, op, tr in reversed(cl):  # od najdalszej tkaniny do szyby
            v = Win.__new__(Win); v.sc = rt.Scene(); v.add(ms); v.add(box(-3, -2, -3.2, 3, 3, -3.1, mat((0.2, 0.2, 0.2), 0.9))); cc, ca, cz = trace(v.sc.done(), [] if not lit else [((0, 0.7, 1.5), 0.3, np.array([1, 0.8, 0.6]) * 0.02)], n, max(ps // 2, 3), i + 50, amb)
            if lit:
                X, Y = np.meshgrid((np.arange(n) + 0.5) / n * W - W / 2, H - (np.arange(n) + 0.5) / n * H); gl = 0.38 + 0.95 * np.exp(-((X - px) ** 2 + (Y - py) ** 2) / 0.30); den = 1 + 0.25 * (cc.mean(2) / max(np.percentile(cc.mean(2)[cz < 1], 70), 1e-4) - 1)
                cc = cc + ca * g * (tr * gl * den)[..., None]
            m = (cz < 1.0) & (cz < z); o = (m * op)[..., None]; c = c * (1 - o) + cc * o; z = np.where(m, cz, z)
        im = rt.tone(c, 0.95); l = im @ [0.3, 0.59, 0.11]; im = l[..., None] + (im - l[..., None]) * 0.9
        return im, np.clip(z / DEP, 0.02, 1)
    except Exception:
        import traceback
        print(i, traceback.format_exc()[-500:], flush=True); return np.zeros((n, n, 3)), np.zeros((n, n))


def ramy(n=512, ss=3):
    """ramy na wprost: barwa z cieniem we wrębach, normalne i krycie (B = 1 - krycie)"""
    for k, (c, r) in enumerate(((1, 1), (2, 1), (3, 2))):
        w = Win.__new__(Win); w.sc = rt.Scene(); frame(w, c, r, (0.80, 0.80, 0.80)); sc = w.sc.done(); N = n * ss; x, y = np.meshgrid((np.arange(N) + 0.5) / N, (np.arange(N) + 0.5) / N)
        o = np.stack([(x - 0.5) * W, (1 - y) * H, np.full_like(x, 1.0)], -1).reshape(-1, 3); aux = {}; im, _ = rt.shade(sc, o, np.tile([0.0, 0, -1], (len(o), 1)), [], lambda d: np.ones((len(d), 3)) * (d[:, 2:3] > 0), 3, np.random.default_rng(k), 0, 0.0, aux)
        g = lambda a: a.reshape(n, ss, n, ss, -1).mean((1, 3)); hit = g((np.linalg.norm(aux['n'], axis=1) > 0.5) * 1.0); im, nr = g(im) / np.maximum(hit, 1e-3), g(aux['n']) / np.maximum(hit, 1e-3)
        z = -aux['p'][:, 2].reshape(N, N); gx, gy = np.gradient(z, axis=1) * N / W, -np.gradient(z, axis=0) * N / H; e = np.stack([np.clip(gx, -0.7, 0.7), np.clip(gy, -0.7, 0.7)], -1); e = g(e)  # fazowane krawędzie listew
        im = np.where(hit > 0.02, im, 0.7); G = np.random.default_rng(9 + k).normal(size=(n, n)); G = np.real(np.fft.ifft2(np.fft.fft2(G) * np.exp(-(np.fft.fftfreq(n)[None] * 60) ** 2 - (np.fft.fftfreq(n)[:, None] * 6) ** 2))); im = im * (1 + 0.05 * G / G.std())[..., None]
        q = np.concatenate([e * 0.5 + 0.5, 1 - hit], -1)
        Image.fromarray((np.clip(im, 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/rama_{k}_c.jpg', quality=90, subsampling=0); Image.fromarray((np.clip(q, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/rama_{k}_n.jpg', quality=93, subsampling=0)


if __name__ == '__main__':
    if 'ramy' in sys.argv:
        ramy(); sys.exit()
    pv = 'podglad' in sys.argv; ids = [int(x) for x in sys.argv[2:] if x.isdigit()] or range(10)
    with Pool(4) as p:
        res = p.map(job, [(i, 224 if pv else 512, 4 if pv else 12) for i in ids], 1)
    o = Image.new('RGB', (5 * 230, -(-len(res) // 5) * 370))
    for k, (im, z) in enumerate(res):
        o.paste(Image.fromarray((im * 255).astype(np.uint8)).resize((224, 365), Image.LANCZOS), (k % 5 * 230, k // 5 * 370))
    o.save(os.path.join(SRC, '..', 'okna.jpg'), quality=90)
    if not pv:
        for i, (im, z) in zip(ids, res):
            nr = np.zeros((512, 512, 3)); nr[..., :2] = 0.5; nr[..., 2] = 1 - z
            if i % 5 == 3:  # żaluzje: szczeliny między listwami należą do ich płaszczyzny (inaczej z ukosa promień wpada w nie co drugi krok i obraz się rozsypuje)
                for f in (np.maximum, np.minimum):
                    q = nr[..., 2].copy()
                    for d in range(1, 6):
                        q[d:] = f(q[d:], nr[:-d, :, 2]); q[:-d] = f(q[:-d], nr[d:, :, 2])
                    nr[..., 2] = q
            Image.fromarray((im * 255 + 0.5).astype(np.uint8)).save(f'{SC}/okno_{i:02d}_c.jpg', quality=90, subsampling=0)
            Image.fromarray((nr * 255 + 0.5).astype(np.uint8)).save(f'{SC}/okno_{i:02d}_n.jpg', quality=92, subsampling=0)
