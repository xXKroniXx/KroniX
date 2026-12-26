"""Dłoń bohatera do widoku z oczu: siatka z 17 kośćmi i skóra z paznokciami, zmarszczkami i ścięgnami (siatka CC0 MakeHuman).
python3 dlonie.py KATALOG_ROBOCZY -> ../../assets/props/dlonie.bin, ../../assets/scans/dlon_{c,n}.jpg
python3 dlonie.py KATALOG_ROBOCZY kosci -> same wagi kości w istniejącym dlonie.bin (po zmianie skora.py, bez wypalania tekstur)
Układ jak w bron.py: środek pięści w (0,0,0), palce ku -z, kciuk ku +y, skala widoku z oczu 1,75. Prawa dłoń; lewa to odbicie."""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'props')]
import numpy as np
import trimesh
from PIL import Image
from scipy.spatial import cKDTree

import body as B
from body import Body, HAND_R
from people import BODY, canonbody, tris

OUT, SC = os.path.join(HERE, '..', '..', 'assets', 'props'), os.path.join(HERE, '..', '..', 'assets', 'scans')
WORK = sys.argv[1] if len(sys.argv) > 1 else '.'
R, SCALE = 1024, 1.75

def hand(build='m1'):
    """wspólna topologia: ściany dłoni i nadgarstka, wierzchołki, trójkąty"""
    g = Body(**BODY[build], grip=1.0); F = canonbody(); f = F[(g.G[:13380, HAND_R] > 0.30)[F].all(1)]
    i, iv = np.unique(f, return_inverse=True); return g, i, tris(iv.reshape(-1, 4))


def seg(X, a, b):
    d = b - a; t = np.clip(((X - a) @ d) / (d @ d), 0, 1); return t, np.linalg.norm(X - a - t[:, None] * d, axis=1)


def vnormals(P, F):
    n = np.zeros_like(P); f = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    for k in range(3):
        np.add.at(n, F[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def bones4(H, vm):
    """numery czterech kości i wagi trzech ostatnich (u8), kolumnami"""
    w = np.round(H.W4[vm] * 255); return b''.join(H.B4[vm][:, k].astype('u1').tobytes() for k in range(4)) + b''.join(w[:, k].astype('u1').tobytes() for k in (1, 2, 3))


def reweight():
    import chwyt
    vm = np.load(os.path.join(WORK, 'dlonie.npz'))['vm']; p = f'{OUT}/dlonie.bin'; raw = zlib.decompress(open(p, 'rb').read()[4:]); name, la, fl, nv, ni = struct.unpack('<16sIIII', raw[8:40]); assert nv == len(vm)
    a = 40 + nv * (6 + 3 + 4 + 1); b = a + nv * (7 if fl & 8 else 3); raw = raw[:8] + struct.pack('<16sIIII', name, la, 2 | 8, nv, ni) + raw[40:a] + bones4(chwyt.Hand(), vm) + raw[b:]
    open(p, 'wb').write(struct.pack('<I', len(raw)) + zlib.compress(raw, 9)); print('dlonie.bin: nowe wagi', nv, 'wierzchołków')


def main():
    import bron
    import xatlas
    bron.R = R
    g, ids, F = hand(); j1 = g.jt; gc = (j1['finger2-1.R'] + j1['finger4-1.R'] + j1['finger2-3.R'] + j1['finger4-3.R']) / 4
    rest = Body(**BODY['m1'], grip=0.0); P0 = rest.P[ids]; N0 = vnormals(P0, F); j = rest.jt
    print('dłoń: %d wierzchołków, %d trójkątów' % (len(ids), len(F)))
    co = xatlas.ChartOptions(); co.max_cost = 6.0; co.normal_deviation_weight = 1.0; tpu = float(np.sqrt(R * R * 0.85 / trimesh.Trimesh(P0, F, process=False).area))
    for _ in range(40):
        a = xatlas.Atlas(); a.add_mesh(P0.astype(np.float32), F.astype(np.uint32), N0.astype(np.float32)); po = xatlas.PackOptions(); po.resolution = R; po.padding = 6; po.texels_per_unit = tpu; po.create_image = False; po.bruteForce = True; a.generate(co, po)
        if a.atlas_count == 1 and a.width <= R and a.height <= R:
            break
        tpu *= 0.95
    vm, FU, uv = a.get_mesh(0); vm, FU = vm.astype(int), FU.astype(int); uv = uv * [a.width / R, a.height / R]
    tri, ba = bron.raster(uv, FU); q = np.flatnonzero(tri.ravel() >= 0); t, b = tri.ravel()[q], ba.reshape(-1, 3)[q]; P, NV = P0[vm], N0[vm]
    X = (P[FU[t]] * b[..., None]).sum(1); N = (NV[FU[t]] * b[..., None]).sum(1); N /= np.linalg.norm(N, axis=1, keepdims=True); mm = X * 1900  # milimetry
    # układ dłoni: oś, grzbiet, w poprzek
    W, K2 = j['wrist.R'], {f: j[f'finger{f}-1.R'] for f in range(1, 6)}; ax = K2[3] - W; ax /= np.linalg.norm(ax); ac = K2[2] - K2[5]; ac -= ax * (ac @ ax); ac /= np.linalg.norm(ac); dn = np.cross(ax, ac); dn *= np.sign(dn @ (N * 1.0).T @ np.ones(len(N)) * 0 + 1)
    pn = np.array([1.0, 0, 0]) if abs(dn[0]) > 0.5 else dn  # prawa ręka wzdłuż tułowia: wnętrze ku +x (lewej stronie postaci)
    if dn @ pn < 0:
        dn = -dn
    palm = N @ dn; back = -palm  # 1 = grzbiet
    vn, fbm = bron.vn, bron.fbm; h = np.zeros(len(X)); red = np.zeros(len(X)); nail = np.zeros(len(X)); edge = np.zeros(len(X)); dark = np.zeros(len(X))
    # najbliższy paliczek
    best = np.full(len(X), 9.0); info = np.zeros((len(X), 3))
    for f in range(1, 6):
        for k in range(1, 4):
            s = f'finger{f}-{k}.R'; tt, d = seg(X, j[s], j[s + '>']); w = d < best; best[w] = d[w]; info[w] = np.stack([np.full(w.sum(), f), np.full(w.sum(), k), tt[w]], 1)
    nmesh = np.zeros((len(X), 3))
    for f in range(1, 6):
        s3 = f'finger{f}-3.R'; a3, b3 = j[s3], j[s3 + '>']; d = b3 - a3; L = np.linalg.norm(d); d = d / L; up = -dn if f > 1 else -(dn * 0.35 - ac * 0.94) * 1.0
        if f == 1:  # paznokieć kciuka patrzy w bok od dłoni
            up = np.cross(d, np.cross(-dn * 0.62 + ac * 0.55, d))
        up = up - d * (up @ d); up /= np.linalg.norm(up); sd = np.cross(d, up); m = (info[:, 0] == f) & (info[:, 1] == 3); Y = X - a3; u, v = (Y @ d) / L, (Y @ sd) * 1900; top = N @ up
        r = (np.abs(Y @ up)[m].max() if m.any() else 0.004) * 1900; wd = {1: 6.9, 2: 5.2, 3: 5.6, 4: 5.2, 5: 4.4}[f]; ln = {1: 0.40, 2: 0.44, 3: 0.44, 4: 0.44, 5: 0.46}[f]
        e = np.maximum(np.abs(v) / wd, np.abs((u - 0.80) / (ln * 0.66))) ; e = (np.abs(v / wd) ** 3.2 + np.abs((u - 0.86) / (ln * 0.80)) ** 3.2) ** (1 / 3.2)
        n = m & (top > 0.30); nail = np.where(n, np.maximum(nail, np.clip((1.0 - e) * 7, 0, 1)), nail); edge = np.where(n, np.maximum(edge, np.exp(-((e - 1.04) / 0.07) ** 2)), edge); h += np.where(n, 0.34 * np.clip((1.0 - e) * 5, 0, 1) - 0.30 * np.exp(-((e - 1.05) / 0.06) ** 2), 0)
        lun = n * np.exp(-(((u - 0.50) / 0.10) ** 2 + (v / 3.4) ** 2)); red -= 0.6 * lun
        red += m * 0.22 * np.clip(u, 0, 1) * (palm > 0)
        # zmarszczki na stawach: poprzeczne bruzdy na grzbiecie, zgięcia od wewnątrz
        for k, amp, wdt in ((1, 0.8, 5.5), (2, 1.0, 5.2), (3, 0.75, 3.4)):
            if f == 1 and k == 1:
                continue
            c = j[f'finger{f}-{k}.R']; dd = j[f'finger{f}-{k}.R>'] - c; dd /= np.linalg.norm(dd); s = ((X - c) @ dd) * 1900; near = np.isin(info[:, 0], [f]) & (np.abs(s) < 14); q0 = s + 1.7 * (vn(mm, 1 / 4.0, f * 7) - 0.5); env = np.exp(-(s / wdt) ** 2) * near
            bk = np.clip(back * 1.4 if f > 1 else (N @ up) * 1.4, 0, 1); h -= amp * env * bk * 0.34 * (0.5 + 0.5 * np.cos(q0 * 2 * np.pi / 2.1)) ** 2; h += amp * 0.16 * env * bk; red += 0.45 * env * bk; dark += 0.22 * env * bk * (0.5 + 0.5 * np.cos(q0 * 2 * np.pi / 2.1)) ** 3
            pk = np.clip(palm * 1.4, 0, 1); cr = np.exp(-(q0 / 0.55) ** 2) + 0.6 * np.exp(-((q0 - 2.4) / 0.45) ** 2); h -= 0.36 * cr * pk * near; dark += 0.32 * cr * pk * near
    # ścięgna i żyły na grzbiecie dłoni
    for f in range(2, 6):
        tt, d = seg(X, W + (K2[f] - W) * 0.15, K2[f]); hb = np.clip(back * 1.6 - 0.2, 0, 1) * (info[:, 1] == 1) * np.clip(tt * 6, 0, 1) * np.clip((1 - tt) * 5, 0, 1); lat = ((X - W) @ ac - (W + (K2[f] - W) * tt[:, None] - W) @ ac if tt.ndim == 0 else np.einsum('ij,j->i', X - (W + (K2[f] - W) * tt[:, None]), ac)) * 1900
        h += 0.42 * np.exp(-(lat / 2.0) ** 2) * hb
    hb = np.clip(back * 1.6 - 0.3, 0, 1) * ((X - W) @ ax < (K2[3] - W) @ ax * 0.98); p2 = np.stack([(X @ ac) * 1900, (X @ ax) * 1900 * 0.42, np.zeros(len(X))], 1); w1 = np.abs(fbm(p2, 1 / 15.0, 2, 31) - 0.5); vein = np.exp(-(w1 / 0.020) ** 2) * hb; h += 0.14 * vein
    # linie wnętrza dłoni
    pk = np.clip(palm * 1.5, 0, 1) * (info[:, 1] == 1); p3 = np.stack([(X @ ac) * 1900, (X @ ax) * 1900, np.zeros(len(X))], 1); w2 = np.abs(fbm(p3, 1 / 26.0, 2, 77) - 0.5); cr = np.exp(-(w2 / 0.010) ** 2) * pk; h -= 0.30 * cr; dark += 0.25 * cr
    # faktura skóry
    fine = fbm(mm, 1 / 0.85, 2, 3); mid = fbm(mm, 1 / 5.0, 3, 13); big = fbm(mm, 1 / 17.0, 2, 23); nn = 1 - np.clip(nail, 0, 1); h += (0.13 * (fine - 0.5) + 0.20 * (mid - 0.5)) * nn
    base = np.array([0.610, 0.460, 0.356]); c = base * (0.88 + 0.24 * mid + 0.10 * (fine - 0.5) * 2)[:, None]; red = np.clip(red + 0.35 * np.clip(palm, 0, 1) + 0.5 * (big - 0.5), 0, 1.3)[:, None]
    c = c * (1 - red * np.array([0.02, 0.24, 0.20])); c = c * (1 - 0.07 * vein[:, None] * np.array([1.2, 0.7, 0.3])); c = c * (1 - 0.75 * np.clip(dark, 0, 0.7))[:, None]
    k = nail[:, None]; c = c * (1 - k) + k * np.array([0.70, 0.52, 0.435]) * (0.95 + 0.1 * mid)[:, None]; c = c * (1 - 0.40 * edge[:, None]); ro = 0.52 + 0.10 * (mid - 0.5) + 0.06 * np.clip(palm, 0, 1); ro = ro * (1 - nail) + 0.27 * nail
    # wysokość (mm) -> normalna: różnice w przestrzeni tekstury na siatce teksel po tekselu
    H, OK = np.zeros((R, R)), np.zeros((R, R), bool); H.ravel()[q] = h; OK.ravel()[q] = 1; H = bron.fill(H[..., None], OK, 4)[..., 0]; px = 1900 / tpu; gx, gy = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) / (2 * px), (np.roll(H, -1, 0) - np.roll(H, 1, 0)) / (2 * px)
    nx, ny = -gx.ravel()[q], gy.ravel()[q]; l = np.sqrt(nx * nx + ny * ny + 1); nx, ny = nx / l, ny / l
    C, NM = np.zeros((R, R, 3)), np.zeros((R, R, 3)); C.reshape(-1, 3)[q] = c; NM.reshape(-1, 3)[q] = np.stack([nx, ny, ro], -1); C, NM = bron.fill(C, OK), bron.fill(NM, OK); hf = lambda x: x.reshape(512, 2, 512, 2, -1).mean((1, 3))
    c8, n8 = np.clip(hf(C), 0, 1) ** (1 / 2.2), hf(NM); n8 = np.concatenate([n8[..., :2] * 0.5 + 0.5, n8[..., 2:]], 2)
    Image.fromarray((c8 * 255 + 0.5).astype(np.uint8)).save(f'{SC}/dlon_c.jpg', quality=92, subsampling=0); Image.fromarray((n8 * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(f'{SC}/dlon_n.jpg', quality=92, subsampling=0)
    print('teksele/mm %.1f, pokrycie %d%%, średnia barwa %s' % (tpu / 1900 / 2, OK.mean() * 100, np.round(c8.reshape(-1, 3).mean(0) * 255)))
    np.savez(os.path.join(WORK, 'dlonie.npz'), vm=vm, uv=uv, FU=FU)
    # jedna siatka w spoczynku z kośćmi (pozy: chwyt.py -> src/chwyty.h); cień własny liczony przy rozchylonych palcach, żeby nie wypalił się między nimi
    import chwyt
    import rt
    H = chwyt.Hand(); vis = np.zeros(len(H.P)); rng = np.random.default_rng(3)
    for sg in (1, -1):  # palce rozchylone w obie strony, kciuk odsunięty: zostaje tylko cień, który jest zawsze
        q = np.zeros(21); q[1] = -0.5; q[[5, 9, 13, 17]] = np.array([0.24, 0.05, -0.11, -0.24]) * sg; Q = H.skin(H.mats(np.eye(3), np.zeros(3), H.joints(q))) / 1900; NQ = vnormals(Q, F); m = trimesh.Trimesh(Q, F, process=False); vv = np.zeros(len(Q))
        if ((Q - Q.mean(0)) * NQ).sum() < 0:
            NQ = -NQ
        for _ in range(96):
            vv += ~m.ray.intersects_any(Q + NQ * 0.0006, rt.hemi(NQ, rng))
        vis = np.maximum(vis, vv)
    sh = 0.40 + 0.60 * np.clip(vis / 96 * 1.1, 0, 1) ** 0.8; V = H.P * chwyt.K; NV = vnormals(V, F); NV = NV if ((V - V.mean(0)) * NV).sum() > 0 else -NV; f = FU
    if (np.cross(V[vm][f[:, 1]] - V[vm][f[:, 0]], V[vm][f[:, 2]] - V[vm][f[:, 0]]) * NV[vm][f[:, 0]]).sum() < 0:
        f = f[:, ::-1]
    u8 = lambda a: np.round(a).astype('u1').tobytes(); b = [struct.pack('<4sI', b'MOD1', 1), struct.pack('<16sIIII', b'DLON', 0, 2 | 8, len(vm), f.size), np.round(V[vm] * 8192).astype('<i2').tobytes(), np.round(NV[vm] * 127).astype('i1').tobytes(), np.round(np.clip(uv, 0, 1) * 65535).astype('<u2').tobytes(),
         u8(sh[vm] * 255), bones4(H, vm), f.astype('<u2').tobytes()]
    raw = b''.join(b); open(f'{OUT}/dlonie.bin', 'wb').write(struct.pack('<I', len(raw)) + zlib.compress(raw, 9)); print('dlonie.bin', len(raw) // 1024, 'KB')


if __name__ == '__main__':
    reweight() if 'kosci' in sys.argv[2:] else main()
