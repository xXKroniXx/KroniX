#!/usr/bin/env python3
# Buduje assets/miasto.bin z ręcznego projektu (plan.py, dzielnice.py, miejsca.py): teren, drogi, działki, nazwy miejsc.
# Użycie: python3 tools/mapa/buduj.py [podglad.png]
import math, random, struct, sys, time, zlib, os
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
from scipy.spatial import cKDTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plan, siec, place, parki, skwery, dzielnice as dz, miejsca as mj
from siec import PROFILE, PORDER, half, full, dlugosci, punkt, kierunek

W, H, C = plan.W, plan.H, 4
GN = W // C + 1
rnd = random.Random(1933)
T0 = time.time()
UW = []


def log(*a):
    print('[%5.1f s]' % (time.time() - T0), *a, flush=True)


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def poly(L, sz=(W, H), k=1.0, val=1, im=None):
    im = im or Image.new('L', sz, 0)
    ImageDraw.Draw(im).polygon([(float(x) * k, float(z) * k) for x, z in L], fill=val)
    return im


def probka(A, x, z, k=1.0, order=1):
    """wartość pola rastrowego (środki kafli w x+0.5) w punktach świata"""
    return nd.map_coordinates(A, [np.asarray(z, float) * k - 0.5, np.asarray(x, float) * k - 0.5], order=order, mode='nearest')


# ================================================================ woda
def woda():
    k = 2
    im = Image.new('L', (W * k, H * k), 0)
    d = ImageDraw.Draw(im)
    L = siec.lagodna(plan.BRZEG, 130)
    d.polygon([(float(p[0]) * k, float(p[1]) * k) for p in L] + [(2800 * k, 2800 * k), (2800 * k, -120 * k)], fill=1)
    osie = []
    for nm, P in plan.RZEKI:
        q = siec.krzywa([p[:2] for p in P], 1.0)
        S0 = dlugosci(np.array([p[:2] for p in P], float))
        S = dlugosci(q)
        w = np.interp(S / S[-1], S0 / S0[-1], [p[2] for p in P])
        for c, r in zip(q, w):
            d.ellipse(((c[0] - r / 2) * k, (c[1] - r / 2) * k, (c[0] + r / 2) * k, (c[1] + r / 2) * k), fill=1)
        osie.append((nm, q, S, w))
    st = []
    for nm, P in plan.STAWY:
        q = siec.krzywa(P + [P[0]], 1.0)
        d.polygon([(float(p[0]) * k, float(p[1]) * k) for p in q], fill=1)
        st.append((nm, q))
    for r in plan.NABRZEZE:
        d.rectangle([v * k for v in r], fill=1)
    for m in plan.MOLA:
        d.rectangle([m[1] * k, m[2] * k, m[3] * k - 1, m[4] * k - 1], fill=0)
    A = np.array(im).astype(bool)
    sd = (nd.distance_transform_edt(A) - nd.distance_transform_edt(~A)).astype(np.float32) / k
    sd = sd.reshape(H, k, W, k).mean((1, 3))  # pole na kaflach
    return sd, osie, st


# ================================================================ drogi na rastrze
def drogi_raster(edges):
    rd = np.full((H, W), 99.0, np.float32)   # odległość od krawędzi jezdni (<0 = jezdnia)
    wk = np.full((H, W), 99.0, np.float32)   # odległość od zewnętrznej krawędzi chodnika lub pobocza
    pr = np.zeros((H, W), np.uint8)          # profil najbliższej drogi
    for e in edges:
        p = PROFILE[e['prof']]
        h, f = half(e['prof']), full(e['prof'])
        L = np.asarray(e['pts'], float)
        m = f + 26
        for (ax, az), (bx, bz) in zip(L[:-1], L[1:]):
            x0, x1 = int(max(0, min(ax, bx) - m)), int(min(W, max(ax, bx) + m))
            z0, z1 = int(max(0, min(az, bz) - m)), int(min(H, max(az, bz) + m))
            if x0 >= x1 or z0 >= z1:
                continue
            X, Z = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(z0, z1) + 0.5)
            dx, dz = bx - ax, bz - az
            t = np.clip(((X - ax) * dx + (Z - az) * dz) / (dx * dx + dz * dz + 1e-9), 0, 1)
            d = np.hypot(X - ax - dx * t, Z - az - dz * t).astype(np.float32)
            R, K, Q = rd[z0:z1, x0:x1], wk[z0:z1, x0:x1], pr[z0:z1, x0:x1]
            np.copyto(Q, PORDER.index(e['prof']), where=d - f < K)
            np.minimum(R, d - h, out=R)
            np.minimum(K, d - f, out=K)
    return rd, wk, pr


# ================================================================ rzeźba
LAKE = -1.1
SZCZYTY = [  # wzgórza: x, z, wysokość, promień x, promień z, kąt
    (300, 230, 40, 150, 120, 20), (430, 180, 18, 130, 90, -10), (190, 560, 30, 120, 110, 0), (360, 610, 24, 110, 90, 30), (620, 130, 26, 150, 90, 5), (880, 200, 20, 170, 110, 15), (70, 380, 26, 100, 140, 0),
    (560, 620, 15, 110, 90, 0), (60, 700, 20, 120, 130, 0), (330, 820, 9, 140, 80, 0), (1080, 130, 12, 150, 90, 0), (1360, 260, 7, 120, 110, 0), (1300, 80, 9, 130, 90, 20), (780, 560, 8, 130, 80, 0),
    (1850, 120, 14, 330, 110, 0), (2180, 110, 11, 130, 130, 0), (1180, 2560, 15, 230, 100, 0), (1420, 2560, 9, 160, 80, 0), (1330, 1080, 2.6, 260, 200, 0), (820, 1100, 2.4, 260, 240, 0), (1900, 440, 2.6, 60, 260, -18),
    (330, 2540, 6, 200, 110, 0), (90, 2260, 5, 130, 160, 0), (100, 1560, 5, 130, 130, 0), (470, 1400, 4, 130, 100, 0), (260, 1180, 3, 110, 90, 0), (740, 2560, 6, 110, 70, 0)]
WAWOZY = [[(2300, 200), (2200, 176), (2110, 196), (2040, 220)], [(2320, 100), (2220, 96), (2130, 60)], [(1900, 250), (1880, 120), (1820, 90)]]


def poziomy(osie, stawy):
    """poziom wody wzdłuż rzek: miasto = jezioro, w górę biegu coraz wyżej"""
    P, V = [], []
    prof = {'Chicago River': ([0, 1], [LAKE, LAKE]), 'North Branch': ([0, 0.42, 0.55, 0.75, 1], [LAKE, LAKE, 0.6, 6.0, 13.0]), 'South Branch': ([0, 0.3, 0.6, 1], [LAKE, LAKE, 0.2, 1.4]),
            'Bubbly Creek': ([0, 1], [LAKE + 0.05, LAKE + 0.05]), 'Potok Cedrowy': ([0, 0.25, 0.5, 1], [13.0, 9.0, 4.0, 1.0])}
    for nm, q, S, w in osie:
        a, b = prof[nm]
        P.append(q[::3])
        V.append(np.interp(S / S[-1], a, b)[::3])
    return np.vstack(P), np.concatenate(V)


def rzezba(sd, osie, stawy, edges, nodes, wk):
    g = np.arange(GN) * C
    X, Z = np.meshgrid(g, g)
    rs = np.random.RandomState(7)

    def szum(s, amp):
        k = int(s * 4) + 2
        a = nd.gaussian_filter(rs.randn(GN + 2 * k, GN + 2 * k), s)[k:-k, k:-k]
        return a / a.std() * amp
    brz = np.interp(g, [p[1] for p in plan.BRZEG], [p[0] for p in plan.BRZEG])[:, None]
    u = brz - X
    N = 0.9 + 3.0 * smooth((u - 200) / 1000) + 1.5 * smooth((u - 1300) / 800)
    for x, z, h, rx, rz, a in SZCZYTY:
        a = math.radians(a)
        dx, dz = X - x, Z - z
        p, q = (dx * math.cos(a) + dz * math.sin(a)) / rx, (-dx * math.sin(a) + dz * math.cos(a)) / rz
        N += h * np.exp(-(p * p + q * q) * 1.15)
    dzikie = smooth((900 - np.hypot(X - 380, (Z - 330) * 1.05)) / 420)
    wies = smooth((720 - X) / 200) + smooth((330 - Z) / 160) * 0.8 + smooth((Z - 2380) / 160) * 0.6
    N += szum(26, 1.0) * (0.25 + 1.3 * np.clip(wies, 0, 1) + 3.2 * dzikie) + szum(9, 1.0) * (0.04 + 0.35 * np.clip(wies, 0, 1) + 1.1 * dzikie) + szum(3.5, 1.0) * 0.28 * dzikie
    for L in WAWOZY:
        q = siec.krzywa(L, 3.0)
        d, i = cKDTree(q).query(np.c_[X.ravel(), Z.ravel()], distance_upper_bound=60)
        d = d.reshape(X.shape)
        gl = 1 - smooth(d / 24)
        dno = np.linspace(LAKE + 0.5, 9, len(q))[np.minimum(i, len(q) - 1)].reshape(X.shape)
        N = N * (1 - gl) + np.minimum(N, dno) * gl
    # poziom wody i brzegi
    P, V = poziomy(osie, stawy)
    dd, ii = cKDTree(P).query(np.c_[X.ravel(), Z.ravel()])
    dd, WL = dd.reshape(X.shape), V[ii].reshape(X.shape).copy()
    sg = nd.map_coordinates(sd, [Z.ravel() - 0.5, X.ravel() - 0.5], order=1, mode='nearest').reshape(X.shape)
    jez = X > brz - 40
    WL[(brz - X) < dd] = LAKE
    WL[jez & (np.abs(Z - 1078) > 30)] = LAKE
    staw = {}
    for nm, q in stawy:
        c = q.mean(0)
        r = np.hypot(*(q - c).T).max() + 46
        m = np.hypot(X - c[0], Z - c[1]) < r
        lv = {'Jezioro Cedrowe': 13.0, 'Laguna Lincoln Park': 0.1, 'Laguna Jackson Park': -0.3}.get(nm)
        if lv is None:
            lv = float(np.percentile(N[m & (sg > -10)], 20)) - 0.6
        staw[nm] = lv
        im = np.array(poly(q))[::1, ::1].astype(bool)
        e = nd.distance_transform_edt(~im)
        eg = nd.map_coordinates(e.astype(np.float32), [Z.ravel() - 0.5, X.ravel() - 0.5], order=1, mode='nearest').reshape(X.shape)
        WL = np.where(eg < 46, lv, WL)
    db = -sg  # odległość od brzegu na lądzie
    mur = mur_maska(X, Z)
    lad = np.maximum(N, WL + 0.55 + 1.0 * smooth(db / 26))
    stok = WL + 0.18 + np.maximum(db, 0) * 0.13 + np.maximum(db - 7, 0) ** 1.5 * 0.07
    klif = (Z < 330) & (X > 2100)
    stok = np.where(klif, WL + 0.12 + np.maximum(db, 0) * 0.05 + np.maximum(db - 9, 0) * 0.62, stok)
    plaza = np.zeros_like(X, bool)
    for x0, z0, x1, z1 in plan.PLAZE:
        plaza |= (X >= x0) & (X <= x1) & (Z >= z0) & (Z <= z1)
    stok = np.where(plaza, WL + 0.05 + np.maximum(db, 0) * 0.075, stok)
    nat = np.where(db > 0, np.minimum(lad, stok), WL - np.minimum(2.4, 0.05 + 0.2 * -np.minimum(db, 0)))
    twd = np.maximum(np.minimum(N, WL + 2.0 + np.maximum(db, 0) * 0.05), WL + 1.9)
    H0 = np.where(mur, np.where(db > -6, twd, twd), nat)
    H0 = nd.gaussian_filter(H0, 0.7, mode='nearest')
    # drogi: profil podłużny wygładzony, w poprzek płasko
    Hs = nd.gaussian_filter(np.where((sg > -1) & ~mur, np.maximum(H0, WL + 1.2), H0), 3.0, mode='nearest')
    pt = lambda x, z, A: nd.map_coordinates(A, [np.asarray(z) / C, np.asarray(x) / C], order=1, mode='nearest')
    hn = np.array([float(pt([n['x']], [n['z']], Hs)[0]) for n in nodes])
    Q, QV, QW = [], [], []
    for e in edges:
        L, S = e['pts'], dlugosci(e['pts'])
        n = max(2, int(S[-1] / 2) + 1)
        s = np.linspace(0, S[-1], n)
        p = np.array([punkt(L, S, q) for q in s])
        h = pt(p[:, 0], p[:, 1], Hs)
        wo = probka(sd, p[:, 0], p[:, 1])
        k = 14 if e['prof'] in 'RG' else 20
        h = nd.gaussian_filter1d(h, k / 2, mode='nearest')
        t = s / S[-1]
        z1, z2 = np.minimum(40, S[-1] / 2), 1
        a = hn[e['a']] - h[0]
        b = hn[e['b']] - h[-1]
        h = h + a * (1 - smooth(s / z1)) + b * smooth(1 - (S[-1] - s) / z1)
        e['s'], e['h'], e['wo'] = s, h, wo
        ok = wo < -2.5
        Q.append(p[ok]); QV.append(h[ok]); QW.append(np.full(ok.sum(), full(e['prof'])))
    Q, QV, QW = np.vstack(Q), np.concatenate(QV), np.concatenate(QW)
    d, i = cKDTree(Q).query(np.c_[X.ravel(), Z.ravel()], k=6, distance_upper_bound=40)
    ok = np.isfinite(d)
    i = np.where(ok, i, 0)
    w = np.where(ok, 1 / (d + 0.6) ** 3, 0)
    hv = (w * QV[i]).sum(1) / np.maximum(w.sum(1), 1e-12)
    dr = np.where(ok[:, 0], d[:, 0] - QW[i[:, 0]], 99).reshape(X.shape)
    hv = hv.reshape(X.shape)
    b = 1 - smooth((dr - 1.5) / 15)
    dz_ = np.where((sg > -2) & ~mur, 0, b)  # pod mostem brzeg zostaje naturalny
    H1 = H0 * (1 - dz_) + hv * dz_
    return H1, WL, sg, mur, staw


def mur_maska(X, Z):
    """gdzie brzeg jest murem (nabrzeże), a gdzie skarpą"""
    m = (Z > 1000) & (Z < 1150) & (X > 1690)
    m |= (X > 1500) & (X < 1760) & (Z > 640) & (Z < 1130)
    m |= (X > 1270) & (X < 1760) & (Z >= 1100) & (Z < 1960)
    m |= (X > 2150) & (Z > 700) & (Z < 1760)
    m |= (X > 2280) & (Z > 2330)
    for _, x0, z0, x1, z1, *_ in plan.MOLA:
        m |= (X > max(x0, 2258) - 1) & (X < x1 + 9) & (Z > z0 - 9) & (Z < z1 + 9)
    return m


# ================================================================ działki
class Dzialki:
    K = 2

    def __init__(s, sd, wk, typ):
        s.sd, s.wk, s.typ = sd, wk, typ
        s.id = np.zeros((H * s.K, W * s.K), np.int32)
        a = (np.arange(H * s.K) + 0.5) / s.K
        for z0 in range(0, H * s.K, 480):  # drogi i woda zajmują raster od razu: jedno sprawdzenie zamiast trzech
            X, Z = np.meshgrid(a, a[z0:z0 + 480])
            s.id[z0:z0 + 480][(probka(wk, X, Z) < 0.0) | (probka(sd, X, Z) > -3.0)] = -9999
        s.b, s.park, s.lot = [], [], []

    def rog(s, x, z, w, d, n):
        """punkty prostokąta; n = normalna frontu (na zewnątrz); u = w prawo patrząc na front od ulicy"""
        u = np.array([n[1], -n[0]])
        return u

    def siatka(s, x, z, w, d, n, zm):
        u = np.array([-n[1], n[0]])
        a = np.linspace(-w / 2 + zm, w / 2 - zm, max(2, int((w - 2 * zm) / 0.8) + 1))
        b = np.linspace(-d / 2 + zm, d / 2 - zm, max(2, int((d - 2 * zm) / 0.8) + 1))
        A, B = np.meshgrid(a, b)
        return x + u[0] * A + n[0] * B, z + u[1] * A + n[1] * B

    def wolne(s, x, z, w, d, n, lad=3.0):
        px, pz = s.siatka(x, z, w, d, n, 0.3)
        if px.min() < 3 or pz.min() < 3 or px.max() > W - 3 or pz.max() > H - 3:
            return False
        return not s.id[(pz * s.K).astype(int), (px * s.K).astype(int)].any()

    def zajmij(s, x, z, w, d, n, nr):
        px, pz = s.siatka(x, z, w, d, n, 0.05)
        u = np.array([-n[1], n[0]])
        R = [(x + u[0] * a * w / 2 + n[0] * b * d / 2, z + u[1] * a * w / 2 + n[1] * b * d / 2) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        x0, x1 = int(min(r[0] for r in R)) - 1, int(max(r[0] for r in R)) + 2
        z0, z1 = int(min(r[1] for r in R)) - 1, int(max(r[1] for r in R)) + 2
        im = Image.new('L', ((x1 - x0) * s.K, (z1 - z0) * s.K), 0)
        ImageDraw.Draw(im).polygon([((r[0] - x0) * s.K - 0.5, (r[1] - z0) * s.K - 0.5) for r in R], fill=1)
        m = np.array(im).astype(bool)
        O = s.id[z0 * s.K:z1 * s.K, x0 * s.K:x1 * s.K]
        O[m & (O == 0)] = nr

    def dodaj(s, **k):
        s.b.append(k)
        s.zajmij(k['x'], k['z'], k['w'], k['d'], k['n'], len(s.b))
        return len(s.b) - 1

    def do_ulicy(s, x, z, n, d, cof, zasieg=90):
        """przesuwa środek tak, by front stał cof od chodnika w kierunku n"""
        t = np.arange(0, zasieg, 0.25)
        v = probka(s.wk, x + n[0] * t, z + n[1] * t)
        i = np.argmax(v < 0.2)
        if v[i] >= 0.2:
            return None
        t = t[i] - cof - d / 2
        return x + n[0] * t, z + n[1] * t

    def ku_ulicy(s, x, z):
        e = 1.5
        for r in range(40):
            gx = float(probka(s.wk, [x + e], [z])[0] - probka(s.wk, [x - e], [z])[0])
            gz = float(probka(s.wk, [x], [z + e])[0] - probka(s.wk, [x], [z - e])[0])
            g = math.hypot(gx, gz)
            if g > 0.5 and float(probka(s.wk, [x], [z])[0]) < 90:
                return np.array([-gx / g, -gz / g])
            e += 1.0
        return None


STR = {'N': (0, -1), 'S': (0, 1), 'W': (-1, 0), 'E': (1, 0)}


def ustaw_miejsca(D):
    kotw = {}

    def wstaw(nm, x, z, w, d, front, cof, zasieg=34, lad=3.0):
        n = np.array(STR[front], float) if front else D.ku_ulicy(x, z)
        if n is None:
            UW.append('brak ulicy przy %s (%d, %d)' % (nm, x, z))
            return None
        for sk in (1, 0.92, 0.85, 0.78, 0.7):
            for o in sorted(np.arange(-zasieg, zasieg + 1, 1.0), key=abs):
                u = np.array([-n[1], n[0]])
                nn = n
                if not front:
                    g = D.ku_ulicy(x + u[0] * o, z + u[1] * o)
                    nn = g if g is not None else n
                p = D.do_ulicy(x + u[0] * o, z + u[1] * o, nn, d * sk, cof)
                if not p or abs((p[0] - x - u[0] * o) * nn[0] + (p[1] - z - u[1] * o) * nn[1]) > 46:
                    continue
                for c in (0, 0.5, 1.2, 2.0):
                    if D.wolne(p[0] - nn[0] * c, p[1] - nn[1] * c, w * sk, d * sk, nn, lad):
                        return p[0] - nn[0] * c, p[1] - nn[1] * c, w * sk, d * sk, nn
        UW.append('nie mieści się: %s (%d, %d)' % (nm, x, z))
        return None

    for m in mj.MIEJSCA:
        r = wstaw(m['id'], m['x'], m['z'], m['w'], m['d'], m['front'], m['cof'])
        if not r:
            continue
        x, z, w, d, n = r
        k = m['kl']
        i = D.dodaj(x=x, z=z, w=w, d=d, n=n, fl=m['fl'], st=dz.ST[m['styl']], sg=dz.SG.get(m['szyld'], -1), kl=2 if k is None else k, id=m['id'], cof=m['cof'])
        kotw[m['id']] = ('b', i, m['nazwa'])
        if m['park']:
            u = np.array([-n[1], n[0]])
            for skp, od, st in ((a, b, c) for a in (1, 0.85, 0.7, 0.55) for b in (0.6, 3, 6, 10, 15, 21, 28) for c in ((-1, 1) if m['strona'] == 'L' else (1, -1))):
                pw = m['park'] * skp
                pd = min(24, max(14, d)) * max(skp, 0.75)
                c = np.array([x, z]) + n * (d / 2) + u * st * (w / 2 + pw / 2 + od)
                p = D.do_ulicy(c[0] - n[0] * pd / 2, c[1] - n[1] * pd / 2, n, pd, 0.0)
                if p and D.wolne(p[0], p[1], pw, pd, n):
                    D.park.append(dict(x=p[0], z=p[1], w=pw, d=pd, n=n, id='p_' + m['id']))
                    D.zajmij(p[0], p[1], pw, pd, n, -len(D.park))
                    break
            else:
                UW.append('brak miejsca na parking: ' + m['id'])
    for id, x, z in mj.STACJE:
        r = wstaw(id, x, z, 17, 13, None, 0.0)
        if r:
            D.lot.append(dict(k='GASSTATION', x=r[0], z=r[1], w=r[2], d=r[3], n=r[4], s=1.0, id=id))
            D.zajmij(*r[:5], -1000 - len(D.lot))
            kotw[id] = ('l', len(D.lot) - 1, 'Stacja benzynowa')
    for id, x, z in mj.WARSZTATY:
        r = wstaw(id, x, z, 15, 14, None, 0.0)
        if r:
            kotw[id] = ('b', D.dodaj(x=r[0], z=r[1], w=r[2], d=r[3], n=r[4], fl=1, st=dz.ST['GARAGE'], sg=dz.SG['garage'], kl=1, id=id, cof=0), 'Warsztat')
    for id, x, z, w, d in mj.PARKINGI:
        r = wstaw(id, x, z, w, d, None, 0.0, 60)
        if r:
            D.park.append(dict(x=r[0], z=r[1], w=r[2], d=r[3], n=r[4], id=id))
            D.zajmij(*r[:5], -len(D.park))
    for m, x, z, w, d, st in mj.WPROST:  # domy tam, gdzie nie ma ulicy (mola): dokładnie w podanym miejscu
        i = D.dodaj(x=float(x), z=float(z), w=w, d=d, n=np.array(STR[m['front']], float), fl=m['fl'], st=dz.ST[m['styl']], sg=dz.SG.get(m['szyld'], -1), kl=2 if m['kl'] is None else m['kl'], id=m['id'], cof=0)
        kotw[m['id']] = ('b', i, m['nazwa'])
    for id, x, z, w, d, f in mj.PARKINGI_WPROST:
        D.park.append(dict(x=float(x), z=float(z), w=w, d=d, n=np.array(STR[f], float), id=id))
        D.zajmij(x, z, w, d, D.park[-1]['n'], -len(D.park))
    for q, (x, z) in enumerate(mj.GOSPODARSTWA):
        r = wstaw('farma_%d' % (q + 1), x, z, 9, 9, None, 7.0, 60)
        if not r:
            continue
        kotw['farma_%d' % (q + 1)] = ('b', D.dodaj(x=r[0], z=r[1], w=r[2], d=r[3], n=r[4], fl=2, st=dz.ST['FARMHOUSE'], sg=-1, kl=1, id='farma_%d' % (q + 1), cof=7), 'Gospodarstwo')
        n, u = r[4], np.array([-r[4][1], r[4][0]])
        for a, b, w, d, st in ((18, -6, 13, 18, 'BARN'), (-14, -9, 10, 7, 'SHED'), (-18, -9, 10, 7, 'SHED')):
            x1, z1 = r[0] + u[0] * a + n[0] * b, r[1] + u[1] * a + n[1] * b
            if D.wolne(x1, z1, w, d, n):
                D.dodaj(x=x1, z=z1, w=w, d=d, n=n, fl=1, st=dz.ST[st], sg=-1, kl=1, id=None, cof=0)
                if st == 'SHED':
                    break
        x1, z1 = r[0] + u[0] * 28 - n[0] * 4, r[1] + u[1] * 28 - n[1] * 4
        if D.wolne(x1, z1, 4, 4, n):
            D.lot.append(dict(k='SILO', x=x1, z=z1, w=4, d=4, n=n, s=1.0, id=None))
            D.zajmij(x1, z1, 4, 4, n, -1000 - len(D.lot))
    for q, (x, z) in enumerate(mj.CHATY):
        r = wstaw('chata_%d' % (q + 1), x, z, 8, 7, None, 5.0, 40)
        if r:
            kotw['chata_%d' % (q + 1)] = ('b', D.dodaj(x=r[0], z=r[1], w=r[2], d=r[3], n=r[4], fl=1, st=dz.ST['CABIN'], sg=-1, kl=1, id='chata_%d' % (q + 1), cof=5), 'Chata')
    for k, x, z, a, sk in mj.OBIEKTY:
        a = math.radians(a)
        D.lot.append(dict(k=k, x=x, z=z, w=0, d=0, n=np.array([math.sin(a), math.cos(a)]), s=sk, id=None))
        r = {'FERRIS': 0, 'BOAT': 0, 'FREIGHTER': 0, 'LIGHTHOUSE': 0, 'STOCKGATE': 0}.get(k, 0) or {'CATTLE': (60, 40), 'WHITECITY': (118, 62), 'RACETRACK': (190, 116), 'GASHOLDER': (18, 18), 'CRANE': (10, 10), 'BANDSTAND': (10, 10), 'FOUNTAIN': (14, 14), 'STATUE': (4, 4), 'GAZEBO': (6, 6), 'LOOKOUT': (8, 8), 'RADIOMAST': (8, 8)}.get(k)
        if r:
            n = D.lot[-1]['n']
            D.zajmij(x, z, r[0], r[1], n, -1000 - len(D.lot))
    return kotw


def pierzeje(D, edges):
    """zabudowa wzdłuż ulic: najpierw główne, potem boczne"""
    kolej = sorted(range(len(edges)), key=lambda i: ('BPMDSRNHG'.index(edges[i]['prof']), i))
    ost = {}
    for i in kolej:
        e = edges[i]
        pr = e['prof']
        if pr in 'HN' or pr == 'G':
            continue
        L, S = e['pts'], dlugosci(e['pts'])
        f = full(pr)
        for bok in (1, -1):
            s0, prob, chy = 1.0, 0, 0
            wyb = None
            while s0 < S[-1] - 4:
                p, t = punkt(L, S, s0 + 3), kierunek(L, S, s0 + 3)
                nz = np.array([-t[1], t[0]]) * bok   # od ulicy w głąb działki
                q = p + nz * (f + 5)
                if not (3 < q[0] < W - 3 and 3 < q[1] < H - 3):
                    s0 += 6
                    continue
                typ = D.typ[int(q[1]), int(q[0])]
                T = dz.TYPY[typ]
                if not T[2] or (pr == 'R' and typ not in ('miasteczko', 'rynek', 'wille', 'fabryki')):
                    s0 += 6
                    wyb = None
                    continue
                if wyb is None:
                    han = pr in 'BMP' and rnd.random() < dz.HANDEL.get(typ, 0)
                    if han:
                        fl = {'barakowa': (1, 3), 'zachod': (1, 3), 'zachodb': (2, 3), 'gold': (3, 6), 'poludnie': (2, 4)}.get(typ, (2, 4))
                        wyb = ['COMMERCIAL', rnd.uniform(5.5, 10), rnd.uniform(12, 17), rnd.randint(*fl), 0.0, 0.0]
                    else:
                        kand = [r for r in T[2] if r[1] != ost.get((i, bok)) or len(T[2]) < 3 or r[1] in ('ROWHOUSE', 'TENEMENT', 'COTTAGE', 'BUNGALOW', 'TWOFLAT', 'COMMERCIAL', 'HOUSE')]
                        c = rnd.choices(kand, [r[0] for r in kand])[0]
                        wyb = [c[1], rnd.uniform(c[2], c[3]), rnd.uniform(c[4], c[5]), rnd.randint(c[6], c[7]), c[8], rnd.uniform(c[9], c[10])]
                        if c[8] > 1.5:
                            wyb[4] = c[8] * rnd.uniform(0.85, 1.2)
                    prob = 0
                st, w, d, fl, cof, gap = wyb
                gap2 = gap if s0 > 1.5 else 0.0
                sm = s0 + gap2 + w / 2
                if sm + w / 2 > S[-1] + 2:
                    if w > 7 and st not in ('VILLA',):
                        wyb = [st, max(5.0, w * 0.75), d, fl, cof, gap]
                        prob += 1
                        if prob > 6:
                            break
                        continue
                    break
                p, t = punkt(L, S, sm), kierunek(L, S, sm)
                nz = np.array([-t[1], t[0]]) * bok
                done = False
                for dd in (0, 0.4, 1.0, 1.8):
                    for sk in (1.0, 0.85, 0.7):
                        if d * sk < 7.5 and sk < 1:
                            continue
                        c = p + nz * (f + cof + dd + d * sk / 2)
                        if D.wolne(c[0], c[1], w, d * sk, -nz):
                            sg = -1
                            if st in ('COMMERCIAL', 'SHOWROOM', 'GARAGE') and T[1]:
                                sg = dz.SG[rnd.choice(dz.SKLEPY[T[1]])] if st == 'COMMERCIAL' else dz.SG['garage'] if st == 'GARAGE' else dz.SG[rnd.choice(('motors', 'autoparts', 'motors'))]
                            elif st == 'HOTEL':
                                sg = dz.SG[rnd.choice(('hotel', 'rooms') if T[0] < 2 else ('hotel', 'hotel', 'grand'))]
                            D.dodaj(x=float(c[0]), z=float(c[1]), w=w, d=d * sk, n=-nz, fl=fl, st=dz.ST[st], sg=sg, kl=T[0], id=None, cof=cof + dd)
                            done = True
                            break
                    if done:
                        break
                if done:
                    ost[(i, bok)] = st
                    s0 = sm + w / 2 + (gap if gap2 == 0 and gap else 0)
                    wyb = None
                else:
                    prob += 1
                    s0 += 1.0
                    if prob % 6 == 5:
                        wyb = [st, max(5.0 if st != 'VILLA' else 12, w * 0.8), max(8, d * 0.9), fl, cof, gap]
                    if prob > 24:
                        wyb = None
                        s0 += 1


def domknij(D):
    """zwarta pierzeja: domy poszerzają się do sąsiada, a w śródmieściu wypełniają kwartał w głąb"""
    zw = {dz.ST[n] for n in ('COMMERCIAL', 'OFFICE', 'SKY', 'DECO', 'HOTEL', 'TENEMENT', 'WAREHOUSE', 'ROWHOUSE', 'SHOWROOM')}
    for i, b in enumerate(D.b):
        if b['id'] or b['st'] not in zw or b['cof'] > 2:
            continue
        T = D.typ[int(b['z']), int(b['x'])]
        n = b['n']
        u = np.array([-n[1], n[0]])
        lim = {'loop': 5.0, 'obrzeze': 4.0, 'levee': 3.0, 'chinatown': 3.0}.get(T, 2.0)
        for q, wym, mx in ((u, 'w', lim), (-u, 'w', lim), (-n, 'd', 7.0 if T == 'loop' else 0.0)):
            r, e = b[wym] / 2, b['d' if wym == 'w' else 'w']
            t = np.array([-q[1], q[0]])
            o = np.linspace(-e / 2 + 0.3, e / 2 - 0.3, max(3, int(e / 0.8)))
            g = 0.0
            while g < mx:
                P = np.array([b['x'], b['z']]) + q * (r + g + 0.45) + t * o[:, None]
                if D.id[(P[:, 1] * 2).astype(int).clip(0, H * 2 - 1), (P[:, 0] * 2).astype(int).clip(0, W * 2 - 1)].any():
                    break
                g += 0.25
            if g >= mx and q is not -n and T not in ('loop', 'obrzeze'):
                g = 0.0  # za szczeliną nie ma sąsiada: zostaje podwórko
            if g > 0.2:
                b['x'], b['z'] = float(b['x'] + q[0] * g / 2), float(b['z'] + q[1] * g / 2)
                b[wym] += g
                D.zajmij(b['x'], b['z'], b['w'], b['d'], n, i + 1)


def rozsun(D):
    """żaden dom nie wchodzi w drugi: zwykły dom ustępuje miejsca nazwanemu, większy mniejszemu"""
    osie = lambda b: (np.array([-b['n'][1], b['n'][0]]), np.array([b['n'][0], b['n'][1]]))
    kom, ile = {}, 0
    for i, b in enumerate(D.b):
        kom.setdefault((int(b['x'] // 24), int(b['z'] // 24)), []).append(i)
    for _ in range(3):
        zm = 0
        for i, b in enumerate(D.b):
            kx, kz = int(b['x'] // 24), int(b['z'] // 24)
            for j in [j for a in (-1, 0, 1, 2, -2) for c in (-1, 0, 1, 2, -2) for j in kom.get((kx + a, kz + c), ()) if j > i]:
                q = D.b[j]
                r = np.array([q['x'] - b['x'], q['z'] - b['z']])
                if math.hypot(*r) > (math.hypot(b['w'], b['d']) + math.hypot(q['w'], q['d'])) / 2:
                    continue
                naj = (9e9, None)
                for o in (*osie(b), *osie(q)):
                    s_ = sum(abs(o @ osie(e)[0]) * e['w'] / 2 + abs(o @ osie(e)[1]) * e['d'] / 2 for e in (b, q)) - abs(r @ o)
                    if s_ < naj[0]:
                        naj = (s_, o)
                g, o = naj
                if g < 0.005:
                    continue
                o = o if r @ o > 0 else -o  # od b do q
                kand = []
                for e, k in ((b, -o), (q, o)):
                    u, n = osie(e)
                    wym = 'w' if abs(k @ u) > abs(k @ n) else 'd'
                    kand.append((1 if e['id'] else 0, -e[wym], e, u * np.sign(k @ u) if wym == 'w' else n * np.sign(k @ n), wym, abs(k @ (u if wym == 'w' else n))))
                kand.sort(key=lambda t: t[:2])
                _, _, e, k, wym, cs = kand[0]
                g = (g + 0.02) / max(cs, 0.5)
                e[wym] -= g
                e['x'], e['z'] = float(e['x'] + k[0] * g / 2), float(e['z'] + k[1] * g / 2)
                zm += 1
        ile += zm
        if not zm:
            break
    log('rozsunięte domy: %d' % ile)


def cechy(D):
    """które ściany widać z ulicy, jak wysokie są przylegające sąsiednie domy, ile miejsca jest za domem"""
    fh = lambda b: 1.45 if b['st'] == dz.ST['BUNGALOW'] else b['fl'] * 1.5 + 0.25
    for i, b in enumerate(D.b):
        n = b['n']
        u = np.array([-n[1], n[0]])
        b['ul'], b['sas'] = 0, [0, 0, 0, 0]
        for k, (q, r, e) in enumerate(((n, b['d'] / 2, b['w']), (u, b['w'] / 2, b['d']), (-n, b['d'] / 2, b['w']), (-u, b['w'] / 2, b['d']))):
            t = np.array([-q[1], q[0]])
            o = np.linspace(-e / 2 + 0.7, e / 2 - 0.7, 5)
            P = np.array([b['x'], b['z']]) + q * (r + 0.45) + t * o[:, None]
            v = D.id[(P[:, 1] * 2).astype(int).clip(0, H * 2 - 1), (P[:, 0] * 2).astype(int).clip(0, W * 2 - 1)]
            if (v > 0).all() and (v != i + 1).all():
                b['sas'][k] = min(fh(D.b[j - 1]) for j in v)
            P2 = np.array([b['x'], b['z']]) + q * (r + 3.0) + t * o[:, None]
            if (probka(D.wk, P2[:, 0], P2[:, 1]) < 1.0).sum() >= 3:
                b['ul'] |= 1 << k
        b['ul'] |= 1
        ty = 0
        for r in np.arange(1, 16, 1.0):
            P = np.array([b['x'], b['z']]) - n * (b['d'] / 2 + r) + u * np.linspace(-b['w'] / 2 + 0.6, b['w'] / 2 - 0.6, 4)[:, None]
            if D.id[(P[:, 1] * 2).astype(int).clip(0, H * 2 - 1), (P[:, 0] * 2).astype(int).clip(0, W * 2 - 1)].any() or (probka(D.wk, P[:, 0], P[:, 1]) < 0.3).any() or (probka(D.sd, P[:, 0], P[:, 1]) > -2).any():
                break
            ty = r
        b['ty'] = ty


# ================================================================ całość
def main():
    sd, osie, stawy = woda()
    log('woda')
    s = plan.ulice()
    s.przetnij_woda(lambda x, z: probka(sd, x, z))
    s.zbuduj()
    for u in s.uwagi:
        UW.append(u)
    for e in s.edges:
        e['pts'] = np.asarray(e['pts'], float)
        e['len'] = float(dlugosci(e['pts'])[-1])
    log('ulice: %d skrzyżowań, %d odcinków, %.0f km' % (len(s.nodes), len(s.edges), sum(e['len'] for e in s.edges) * 1.9 / 1000))
    rd, wk, pr = drogi_raster(s.edges)
    log('drogi na rastrze')
    HM, WL, sg, mur, staw = rzezba(sd, osie, stawy, s.edges, s.nodes, wk)
    log('rzeźba %.1f … %.1f' % (HM.min(), HM.max()))
    nazwy = list(dz.TYPY)
    im = Image.new('L', (W, H), 0)
    for i, (t, n, P) in enumerate(dz.DZIELNICE):
        poly(P, im=im, val=i)
    dzi = np.array(im)
    typ = np.array([dz.DZIELNICE[i][0] for i in range(len(dz.DZIELNICE))])[dzi]
    D = Dzialki(sd, wk, typ)
    for a in plan.TORY:  # nasypy kolejowe blokują działki
        q = siec.lagodna(a[1], a[2])
        S = dlugosci(q)
        for t in np.arange(0, S[-1], 3):
            p, k = punkt(q, S, t), kierunek(q, S, t)
            if 6 < p[0] < W - 6 and 6 < p[1] < H - 6:
                D.zajmij(p[0], p[1], a[3] + 1.5, 4, k, -5000)
    kotw = ustaw_miejsca(D)
    for q in mj.PLAC_WPROST:
        if q[0] in ('WARSZTAT',):
            D.zajmij(q[1], q[2], q[3], q[4], np.array(STR[q[5]], float), -6500)
    log('miejsca: %d domów, %d parkingów' % (len(D.b), len(D.park)))
    parki.rezerwuj(D, W, H, UW)
    pierzeje(D, s.edges)
    domknij(D)
    rozsun(D)
    place.znajdz(D, W, H, log)
    parki.dociagnij(D, log)
    skwery.zbuduj(D, W, H, log)
    parki.buduj(D, W, H, UW, log)
    D.plac += [dict(k=r, x=x, z=z, w=w, d=d, n=np.array(n), r=odm, h=h) for r, x, z, w, d, n, odm, h in D.ploty]
    cechy(D)
    log('zabudowa: %d domów' % len(D.b))
    import collections
    print('  ', collections.Counter(dz.STYLE[b['st']] for b in D.b).most_common())
    # podwyższenia pod domami
    g = np.arange(GN) * C
    pt = lambda x, z: float(nd.map_coordinates(HM, [[z / C], [x / C]], order=1, mode='nearest')[0])
    Hp, Wp = np.zeros_like(HM), np.zeros_like(HM)
    for b in D.b + D.park + D.lot:
        n = b['n']
        w, d = max(b['w'], 3), max(b['d'], 3)
        u = np.array([-n[1], n[0]])
        fx, fz = b['x'] + n[0] * (d / 2 + b.get('cof', 0) * 0.6), b['z'] + n[1] * (d / 2 + b.get('cof', 0) * 0.6)
        h = np.mean([pt(fx + u[0] * a * w / 2, fz + u[1] * a * w / 2) for a in (-0.7, 0, 0.7)])
        b['y'] = h
        if b.get('k') in ('BOAT', 'FREIGHTER', 'LIGHTHOUSE', 'FERRIS', 'STOCKGATE'):
            continue
        r = math.hypot(w, d) / 2 + 10
        i0, i1, j0, j1 = int(max(0, (b['x'] - r) // C)), int(min(GN - 1, (b['x'] + r) // C + 1)), int(max(0, (b['z'] - r) // C)), int(min(GN - 1, (b['z'] + r) // C + 1))
        X, Z = np.meshgrid(g[i0:i1 + 1], g[j0:j1 + 1])
        a = np.abs((X - b['x']) * u[0] + (Z - b['z']) * u[1]) - w / 2
        c = np.abs((X - b['x']) * n[0] + (Z - b['z']) * n[1]) - d / 2
        q = np.hypot(np.maximum(a, 0), np.maximum(c, 0))
        k = 1 - smooth((q - 2.0) / 7)
        k = k ** 2
        Hp[j0:j1 + 1, i0:i1 + 1] += h * k * k
        Wp[j0:j1 + 1, i0:i1 + 1] += k * k
    wkg = nd.map_coordinates(wk, [np.repeat(g, GN) - 0.5, np.tile(g, GN) - 0.5], order=1, mode='nearest').reshape(GN, GN)
    k = np.minimum(1, Wp) * smooth((wkg + 1.0) / 3.0)
    HM = HM * (1 - k) + np.where(Wp > 0, Hp / np.maximum(Wp, 1e-9), 0) * k
    log('teren pod domami')
    return dict(sd=sd, osie=osie, stawy=stawy, siec=s, rd=rd, wk=wk, pr=pr, HM=HM, WL=WL, mur=mur, dzi=dzi, D=D, kotw=kotw, staw=staw)


# ================================================================ zapis
def kontury(sd, maska, eps=0.08):
    """linie brzegu (sd = 0) jako łamane, ląd po lewej; tylko tam, gdzie maska (nabrzeże murowane)"""
    seg = {}
    h, w = sd.shape
    a, b, c, d = sd[:-1, :-1], sd[:-1, 1:], sd[1:, 1:], sd[1:, :-1]
    kod = (a > 0) * 1 + (b > 0) * 2 + (c > 0) * 4 + (d > 0) * 8
    zz, xx = np.nonzero((kod != 0) & (kod != 15) & maska[:-1, :-1])
    TAB = {1: [(3, 0)], 2: [(0, 1)], 3: [(3, 1)], 4: [(1, 2)], 5: [(3, 0), (1, 2)], 6: [(0, 2)], 7: [(3, 2)], 8: [(2, 3)], 9: [(2, 0)], 10: [(0, 1), (2, 3)], 11: [(2, 1)], 12: [(1, 3)], 13: [(1, 0)], 14: [(0, 3)]}
    nast, start = {}, {}
    for z, x in zip(zz, xx):
        v = (sd[z, x], sd[z, x + 1], sd[z + 1, x + 1], sd[z + 1, x])
        P = ((x, z), (x + 1, z), (x + 1, z + 1), (x, z + 1))
        def pk(k):
            i, j = k, (k + 1) % 4
            t = v[i] / (v[i] - v[j])
            key = (min(P[i], P[j]), max(P[i], P[j]))
            return key, (P[i][0] + (P[j][0] - P[i][0]) * t + 0.5, P[i][1] + (P[j][1] - P[i][1]) * t + 0.5)
        for e0, e1 in TAB[int(kod[z, x])]:
            k0, p0 = pk(e0)
            k1, p1 = pk(e1)
            nast[k0] = (k1, p0, p1)
    maj = {v[0] for v in nast.values()}
    out = []
    for poczatki in (sorted([k for k in nast if k not in maj]), None):
        while nast:
            if poczatki is None:
                k = min(nast)
            else:
                if not poczatki:
                    break
                k = poczatki.pop(0)
                if k not in nast:
                    continue
            L = [nast[k][1]]
            while k in nast:
                k, _, q = nast.pop(k)
                L.append(q)
            if len(L) > 4:
                out.append(uprosc(np.array(L), eps))
    return out


def uprosc(L, eps):
    zost = np.zeros(len(L), bool)
    zost[[0, -1]] = True
    st = [(0, len(L) - 1)]
    while st:
        a, b = st.pop()
        if b - a < 2:
            continue
        v = L[b] - L[a]
        q = L[a + 1:b] - L[a]
        l = np.hypot(*v)
        d = np.abs(q[:, 0] * v[1] - q[:, 1] * v[0]) / l if l > 1e-6 else np.hypot(*q.T)
        k = int(d.argmax())
        if d[k] > eps or b - a > 40:
            k = k + a + 1 if d[k] > eps else (a + b) // 2
            zost[k] = True
            st += [(a, k), (k, b)]
    return L[zost]


def kafle(R):
    G = np.full((H, W), ord(';'), np.uint8)
    las = Image.new('L', (W, H), 1)
    im = Image.new('L', (W, H), ord(';'))
    for c, g, P in dz.TEREN:
        poly(P, im=im, val=ord(c))
        poly(P, im=las, val=g)
    G = np.array(im)
    las = np.array(las)
    typ, D = R['D'].typ, R['D']
    rs = np.random.RandomState(3)
    ziarno = nd.gaussian_filter(rs.randn(H, W), 6)
    ziarno /= ziarno.std()
    for t, c in (('loop', 'o'), ('obrzeze', 'o'), ('rivernorth', 'o'), ('levee', 'o'), ('chinatown', 'o'), ('motory', 'o'), ('fabryki', 'l'), ('rzeznie', 'o'), ('huta', 'l'), ('rynek', 'o')):
        G[(typ == t) & (G == ord(';'))] = ord(c)
    for t in ('gold', 'oldtown', 'zachod', 'kenwood', 'beverly', 'wille', 'miasteczko', 'zachodb', 'poludnie'):
        G[(typ == t) & (G == ord(';'))] = ord('"')
    for t, k in (('polonia', 0.2), ('italia', 0.9), ('barakowa', 0.3), ('zachodb', -0.7), ('poludnie', -0.8)):
        G[(typ == t) & (ziarno < k) & np.isin(G, (ord(';'), ord('"')))] = ord('l')
    G[np.isin(typ, ('polonia', 'italia', 'barakowa')) & (G == ord(';'))] = ord('"')
    las[np.isin(typ, ('loop', 'obrzeze', 'rivernorth', 'levee', 'chinatown', 'motory', 'fabryki', 'rzeznie', 'huta', 'italia', 'rynek')) & (G != ord('"'))] = 0
    sd, rd, wk, pr = R['sd'], R['rd'], R['wk'], R['pr']
    for x0, z0, x1, z1 in plan.PLAZE:
        q = np.zeros((H, W), bool)
        q[z0:z1, x0:x1] = True
        G[q & (sd < 0) & (sd > -17) & (rd > 2)] = ord('v')
    zurek = (sd < 0) & (sd > -3.5) & ~R['murk'] & (G != ord('v'))
    G[zurek & (ziarno > 0.4)] = ord('/')
    las[(sd > -3) | np.isin(G, (ord('v'), ord('}'), ord('(')))] = 0
    G[sd > 0] = ord('~')
    chod = np.isin(pr, [PORDER.index(c) for c in 'SMBPD'])
    G[(wk < 0) & chod] = ord(',')
    G[(wk < 0) & ~chod] = ord('/')
    G[(wk < 0) & (pr == PORDER.index('H')) & (nd.distance_transform_edt(D.parkm == 0) < 5)] = ord('"')  # trawa parku dochodzi do samej jezdni obwodnicy
    G[rd < 0] = ord('.')
    G[(rd < 0) & (pr == PORDER.index('G'))] = ord('l')
    G[(sd > -0.5) & (wk < 0) & (rd < 0)] = ord('+')
    G[(sd > -0.5) & (wk < 0) & (rd >= 0)] = ord('*')
    im = Image.new('L', (W, H), 0)
    d = ImageDraw.Draw(im)
    for e in R['siec'].edges:
        m = PROFILE[e['prof']]['med']
        if m > 0 and e['len'] > 44:
            q = siec.odcinek(e['pts'], dlugosci(e['pts']), 14, e['len'] - 14)
            d.line([tuple(v) for v in q], fill=1, width=max(1, int(m)))
    G[(np.array(im) > 0) & np.isin(G, (ord('.'), ord('+')))] = ord('"')
    for _, x0, z0, x1, z1, sr, br, sz in plan.MOLA:  # pokład mola: deski przy brzegu, bruk w środku
        q = np.zeros((H, W), bool)
        q[z0:z1, x0:x1] = True
        q &= (sd < 0.3) & (wk > 0.5)
        G[q] = ord(br)
        if sz:
            q[:z0 + sz] = q[z1 - sz:] = False
            q[:, x1 - sz:] = False
            G[q] = ord(sr)
        las[z0 - 2:z1 + 2, x0:x1 + 2] = 0
    for x0, z0, x1, z1, c in plan.PLACE:
        q = np.zeros((H, W), bool)
        q[z0:z1, x0:x1] = True
        q &= (sd < 0) & (wk > 0.3)
        G[q] = ord(c)
        las[q] = 0
    I = D.id.reshape(H, 2, W, 2)
    maxi = I.max((1, 3))
    G[(I > 0).sum((1, 3)) >= 2] = ord('U')
    las[maxi != 0] = 0
    G[(D.parkm > 0) & (rd > 0) & (wk > 0) & np.isin(G, (ord(';'), ord('"'), ord('/'), ord('l'), ord('o')))] = ord('"')
    las[(D.parkm > 0) | D.skm] = 0
    G[D.skm & (rd > 0.4) & (wk > -1.0) & np.isin(G, (ord(';'), ord('/'), ord('l'), ord('o'), ord(':'), ord('='), ord(',')))] = ord('"')  # także pod skrajem chodnika: trawa dochodzi do samych płyt
    park = ((I < 0) & (I > -1000)).sum((1, 3)) >= 2
    G[park] = ord('c')
    for i, b in enumerate(D.lot):
        if b['w']:
            G[(I == -1001 - i).sum((1, 3)) >= 2] = ord('o' if b['k'] == 'GASSTATION' else 'l')
    zn = np.array([ord(p.get('kafel', place.WYM[p['k']][4]) or '\0') for p in D.plac] or [0], np.uint8)
    I2 = np.where((I <= -7001) & (I > -9000), -7000 - I, 0)
    m = (I2 > 0).sum((1, 3)) >= 2
    q = zn[I2.max((1, 3))[m] - 1]
    G[m] = np.where(q > 0, q, G[m])  # 0: działka na wodzie albo na cudzym podłożu
    las[m] = 0
    G[D.aleje & (D.parkm > 0) & (rd > 0) & (wk > 0) & np.isin(G, (ord('"'), ord('v')))] = ord('/')
    las[(wk < 1.5)] = 0
    return G, las


def zapisz(R, plik):
    s, D = R['siec'], R['D']
    X, Z = np.meshgrid(np.arange(W) + 0.5, np.arange(H) + 0.5)
    R['murk'] = mur_maska(X, Z)
    G, las = kafle(R)
    log('kafle')
    HM = np.clip(np.round(R['HM'] * 256), -32000, 32000).astype(np.int32)
    out = []

    def sek(tag, dane):
        out.append(tag.encode() + struct.pack('<I', len(dane)) + dane)

    def deltax(a, typ):
        a = a.astype(np.int32)
        q = a.copy()
        q[:, 1:] -= a[:, :-1]
        q[1:, 0] -= a[:-1, 0]
        b = q.astype(typ).tobytes()
        if typ == '<i2':
            b = np.frombuffer(b, np.uint8).reshape(-1, 2).T.tobytes()
        return b
    sek('NAGL', struct.pack('<4i', W, H, C, GN))
    sek('WYSO', deltax(HM, '<i2'))
    sek('POZW', deltax(np.clip(np.round(R['WL'] * 256), -32000, 32000), '<i2'))
    sek('KAFL', G.tobytes())
    dg = np.zeros((GN, GN), np.uint8)
    dg[:W // C, :H // C] = R['dzi'][C // 2::C, C // 2::C]
    sek('DZIE', dg.tobytes())
    lg = np.zeros((GN, GN), np.uint8)
    lg[:W // C, :H // C] = las[C // 2::C, C // 2::C]
    g = np.arange(GN) * C
    mg = mur_maska(*np.meshgrid(g, g))
    sek('LASY', (lg | (mg.astype(np.uint8) << 7)).tobytes())
    sd2 = R['sd'].reshape(H // 2, 2, W // 2, 2).mean((1, 3))
    sek('BRZE', deltax(np.clip(np.round(sd2 * 8), -127, 127), 'i1'))
    # napisy
    nap, gdzie = bytearray(b'\0'), {}

    def txt(v):
        if not v:
            return 0
        if v not in gdzie:
            gdzie[v] = len(nap)
            nap.extend(v.encode() + b'\0')
        return gdzie[v]
    # skrzyżowania
    q = b''
    TN = list(dz.TYPY)
    for i, n in enumerate(s.nodes):
        kl = [(s.edges[e]['prof'], s.edges[e]['name']) for e, _ in n['inc']]
        gl = {b for a, b in kl if a in 'BMP'}
        t = D.typ[min(H - 1, int(n['z'])), min(W - 1, int(n['x']))]
        sw = len(n['inc']) >= 3 and (len(gl) >= 2 or (t == 'loop' and len(n['inc']) > 2)) and t not in ('miasteczko', 'rynek', 'nic', 'wille', 'beverly') and not any(a == 'H' for a, b in kl)
        sw = sw or (len(n['inc']) >= 3 and any(a == 'H' for a, b in kl) and any(a in 'BMP' for a, b in kl))
        n['sw'] = int(sw)
        q += struct.pack('<2fBB2x', n['x'], n['z'], int(sw), len(n['inc']))
    sek('WEZL', q)
    log('sygnalizacja na %d skrzyżowaniach' % sum(n['sw'] for n in s.nodes))
    q, pts, mosty, np_, nm = b'', b'', b'', 0, 0
    HS = nd.spline_filter(R['HM'], order=2, mode='nearest') if False else R['HM']
    wys = lambda x, z: float(nd.map_coordinates(HS, [[z / C], [x / C]], order=1, mode='nearest')[0])
    for i, e in enumerate(s.edges):
        L, S = e['pts'], dlugosci(e['pts'])
        ss = []
        for a, b in zip(S[:-1], S[1:]):
            k = max(1, int(math.ceil((b - a) / 9)))
            ss += [a + (b - a) * j / k for j in range(k)]
        ss.append(S[-1])
        P = np.array([punkt(L, S, v) for v in ss])
        q += struct.pack('<2hBBHii', e['a'], e['b'], PORDER.index(e['prof']), (1 if e['szyny'] else 0) | (2 if e['el'] else 0) | (4 if e['poziom'] else 0), txt(e['name']), np_, len(P))
        pts += P.astype('<f4').tobytes()
        np_ += len(P)
        # mosty: odcinki nad wodą z zapasem na przyczółki
        t = np.arange(0, S[-1], 0.5)
        K = np.array([punkt(L, S, v) for v in t])
        mokro = probka(R['sd'], K[:, 0], K[:, 1]) > -1.2
        j = 0
        while j < len(t):
            if not mokro[j]:
                j += 1
                continue
            a = j
            while j + 1 < len(t) and (mokro[j + 1] or mokro[j + 1:j + 16].any()):
                j += 1
            s0, s1 = max(0.0, t[a] - 1.5), min(S[-1], t[j] + 1.5)
            A, B = punkt(L, S, s0), punkt(L, S, s1)
            m = punkt(L, S, (s0 + s1) / 2)
            wl = float(nd.map_coordinates(R['WL'], [[m[1] / C], [m[0] / C]], order=1, mode='nearest')[0])
            ya, yb = wys(*A), wys(*B)
            g_ = max(0.12, min(1.4, (s1 - s0) * 0.028))
            g_ = max(g_, wl + 1.5 - (ya + yb) / 2)
            mosty += struct.pack('<hBB5f', i, 0 if e['prof'] == 'G' else 1 if e['prof'] == 'R' else 2, 0, s0, s1, ya, yb, g_)
            nm += 1
            j += 1
    sek('ODCI', q)
    sek('PUNK', pts)
    sek('MOST', mosty)
    log('%d mostów, %d punktów dróg' % (nm, np_))
    q = b''
    id2 = {}
    for i, b in enumerate(D.b):
        if b['id']:
            id2[b['id']] = i
        q += struct.pack('<6f8BHH4BhH', b['x'], b['z'], b['y'], b['w'], b['d'], math.atan2(b['n'][0], b['n'][1]), b['fl'], b['st'], b['kl'], b['ul'], b['sg'] & 255, int(b['ty']), int(min(255, b['cof'] * 16)), 0,
                         rnd.randrange(65536), 0, *[int(min(255, v * 4)) for v in b['sas']], -1, 0)
    sek('DOMY', q)
    q = b''
    for b in D.park:
        q += struct.pack('<6fHH', b['x'], b['z'], b['y'], b['w'], b['d'], math.atan2(b['n'][0], b['n'][1]), txt(b['id']), 0)
    sek('PARK', q)
    q = b''
    for b in D.lot:
        k = DK.index(b['k'])
        q += struct.pack('<7fHH', b['x'], b['z'], b['y'], b['w'], b['d'], math.atan2(b['n'][0], b['n'][1]), b['s'], k, txt(b['id']))
    sek('OBIE', q)
    q = b''
    for p in D.plac:
        q += struct.pack('<5fHBB', p['x'], p['z'], p['w'], p['d'], math.atan2(p['n'][0], p['n'][1]), p['h'], place.PL[p['k']], p['r'])
    sek('PLAC', q)
    q, pts = b'', b''
    for hw, p in mj.PROMENADY:
        q += struct.pack('<HBBf', len(p), 0, 0, hw)
        pts += np.array(p, '<f4').tobytes()
    sek('PROM', q)
    sek('PROP', pts)
    q, pts = b'', b''
    for hw, naw, szp, p in D.alejki:
        q += struct.pack('<HBBf', len(p), naw, 0, hw)
        pts += np.array(p, '<f4').tobytes()
    sek('ALEJ', q)
    sek('ALEP', pts)
    sek('DRZE', b''.join(struct.pack('<HHBB', int(x * 16), int(z * 16), r, int(k * 100)) for x, z, r, k in sorted(D.drzewa, key=lambda t: (int(t[1] // 48), int(t[0] // 48)))))
    q = b''
    for k, (rodz, i, nazwa) in R['kotw'].items():
        b = D.b[i] if rodz == 'b' else D.lot[i]
        n = b['n']
        f = b['d'] / 2 + 0.9
        q += struct.pack('<HHhBB3f', txt(k), txt(nazwa), i, 0 if rodz == 'b' else 1, 0, b['x'] + n[0] * f, b['z'] + n[1] * f, math.atan2(n[0], n[1]))
    for i, b in enumerate(D.park):
        n = b['n']
        q += struct.pack('<HHhBB3f', txt(b['id']), txt('Parking'), i, 2, 0, b['x'], b['z'], math.atan2(n[0], n[1]))
    sek('MIEJ', q)
    q = b''
    for i, (t, n, P) in enumerate(dz.DZIELNICE):
        q += struct.pack('<HBB', txt(n), TN.index(t), dz.TYPY[t][0])
    sek('NDZI', q)
    # mury nabrzeży
    q, pt_, k = b'', b'', 0
    for L in kontury(R['sd'], R['murk']):
        q += struct.pack('<ii', k, len(L))
        pt_ += L.astype('<f4').tobytes()
        k += len(L)
    sek('MURY', q)
    sek('MURP', pt_)
    log('mury nabrzeży: %d punktów' % k)
    # tory: polilinia z wysokością i miejscami wiaduktów
    q, pt_, wi, k = b'', b'', b'', 0
    for ti, (nz, P, rr, sz) in enumerate(plan.TORY):
        L = siec.lagodna(P, rr)
        S = dlugosci(L)
        t = np.arange(0, S[-1] + 3, 3.0)
        t[-1] = S[-1]
        K = np.array([punkt(L, S, v) for v in t])
        h = np.array([wys(np.clip(a, 0, W - 5), np.clip(b, 0, H - 5)) for a, b in K])
        wo = probka(R['wk'], K[:, 0], K[:, 1])
        y = nd.gaussian_filter1d(nd.maximum_filter1d(h, 9), 14, mode='nearest') + 3.0
        if ti == 0:
            y = np.where(t > S[-1] - 150, np.maximum(h + 0.1, y - 2.9 * smooth((t - S[-1] + 150) / 120)), y) if False else y
        q += struct.pack('<HHiif', txt(nz), 0, k, len(K), sz)
        pt_ += np.c_[K[:, 0], y, K[:, 1]].astype('<f4').tobytes()
        t2 = np.arange(0, S[-1], 0.5)
        K2 = np.array([punkt(L, S, v) for v in t2])
        m = (probka(R['wk'], K2[:, 0], K2[:, 1]) < 0.4) | (probka(R['sd'], K2[:, 0], K2[:, 1]) > -1.5)
        j = 0
        while j < len(t2):
            if not m[j]:
                j += 1
                continue
            a = j
            while j + 1 < len(t2) and m[j + 1:j + 5].any():
                j += 1
            wi += struct.pack('<hh2f', ti, 0, max(0, t2[a] - 0.6), t2[j] + 0.6)
            j += 1
        k += len(K)
    sek('TORY', q)
    sek('TORP', pt_)
    sek('WIAD', wi)
    sek('NAPI', bytes(nap))
    raw = b'KXM1' + b''.join(out)
    z = zlib.compress(raw, 9)
    with open(plik, 'wb') as f:
        f.write(struct.pack('<II', 0x31504D4B, len(raw)) + z)
    log('zapisano %s: %.0f KB (po rozpakowaniu %.1f MB)' % (plik, len(z) / 1024, len(raw) / 1e6))
    for o in out:
        print('   ', o[:4].decode(), len(o) - 8, '->', len(zlib.compress(o[8:], 6)))
    return G, las


DK = ('CHIMNEY GASHOLDER WATERTOWER STOCKGATE CATTLE BOXCAR TANKCAR LOCO SILO CRANE FOUNTAIN STATUE BANDSTAND GAZEBO LIGHTHOUSE BOAT FREIGHTER CABIN WOODPILE LOOKOUT RADIOMAST LUMBER COAL STALL '
      'GASSTATION PARKROW PARKBOOTH TERMINAL HANGAR TRIMOTOR BIPLANE WINDSOCK RACETRACK GRANDSTAND WHITECITY FERRIS CAROUSEL TENT LOADBAY TRUCKSPOT').split()


def podglad(R, plik, k=1):
    HM = nd.zoom(R['HM'], (W / GN * 1.0), order=1)[:H, :W]
    HM = np.pad(HM, ((0, H - HM.shape[0]), (0, W - HM.shape[1])), mode='edge')
    gz, gx = np.gradient(HM)
    cien = np.clip(1 - gx * 1.6 - gz * 1.6, 0.45, 1.5)
    KOL = {';': (150, 160, 105), '"': (140, 175, 100), '{': (95, 125, 75), '(': (215, 190, 110), '}': (150, 120, 85), 'o': (175, 172, 166), 'l': (160, 135, 105)}
    im = Image.new('RGB', (W, H), (190, 185, 170))
    d = ImageDraw.Draw(im)
    for c, g, P in dz.TEREN:
        d.polygon(P, fill=KOL[c])
    A = np.array(im).astype(float)
    miasto = R['dzi'] > 0
    A[miasto & (A == KOL[';']).all(2)] = (170, 175, 140)
    A *= cien[..., None]
    A[R['sd'] > 0] = (90, 130, 170)
    pr = R['pr']
    A[R['wk'] < 0] = (205, 200, 190)
    asf = R['rd'] < 0
    A[asf] = (95, 95, 98)
    A[asf & (pr == PORDER.index('G'))] = (170, 145, 110)
    im = Image.fromarray(np.clip(A, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    rng = random.Random(1)
    KS = {'TENEMENT': (150, 75, 60), 'TWOFLAT': (175, 105, 80), 'BUNGALOW': (200, 140, 95), 'COMMERCIAL': (190, 85, 110), 'OFFICE': (120, 120, 170), 'SKY': (80, 85, 150), 'DECO': (90, 95, 165), 'WAREHOUSE': (120, 85, 70), 'FACTORY': (110, 90, 90),
          'ROWHOUSE': (185, 130, 110), 'MANSION': (220, 170, 90), 'VILLA': (235, 190, 80), 'COTTAGE': (185, 165, 130), 'COURT': (160, 100, 120), 'HOTEL': (170, 60, 140), 'SHOWROOM': (60, 150, 150), 'CHURCH': (240, 240, 220), 'HOUSE': (215, 160, 120)}
    for b in R['D'].b:
        n = b['n']; u = np.array([-n[1], n[0]])
        q = [(b['x'] + u[0] * a * b['w'] / 2 + n[0] * c * b['d'] / 2, b['z'] + u[1] * a * b['w'] / 2 + n[1] * c * b['d'] / 2) for a, c in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        d.polygon(q, fill=KS.get(dz.STYLE[b['st']], (90, 60, 60)), outline=(60, 40, 40) if not b['id'] else (255, 0, 0))
    for b in R['D'].park:
        n = b['n']; u = np.array([-n[1], n[0]])
        d.polygon([(b['x'] + u[0] * a * b['w'] / 2 + n[0] * c * b['d'] / 2, b['z'] + u[1] * a * b['w'] / 2 + n[1] * c * b['d'] / 2) for a, c in ((-1, -1), (1, -1), (1, 1), (-1, 1))], fill=(70, 70, 120))
    for a in plan.TORY:
        d.line([tuple(p) for p in siec.lagodna(a[1], a[2])], fill=(40, 30, 30), width=int(a[3]))
    parki.rysuj(R['D'], d)
    im.save(plik)


if __name__ == '__main__':
    R = main()
    for u in UW:
        print('UWAGA', u)
    zapisz(R, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'assets', 'miasto.bin'))
    if len(sys.argv) > 1:
        podglad(R, sys.argv[1])
        log('podgląd')
