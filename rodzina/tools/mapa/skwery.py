# Skwery: małe parki wycięte z miejsca, które naprawdę jest wolne. Brzeg idzie równo z krawędzią chodnika (po łuku, po skosie, w klin)
# i wzdłuż ścian sąsiednich domów, wejścia są tam, gdzie skwer dotyka ulicy, a alejki prowadzą od nich do środka.
# Wynik trafia do listy parków (parki.py): te same alejki z krawężnikami, ławki, latarnie i drzewa co w dużych parkach.
import heapq, math
import numpy as np
from scipy import ndimage as nd
import dzielnice as dz
import parki

DOMY = {dz.ST[n] for n in ('TENEMENT', 'TWOFLAT', 'BUNGALOW', 'HOUSE', 'ROWHOUSE', 'MANSION', 'VILLA', 'COTTAGE', 'COURT')}
BOGATE = ('loop', 'gold', 'kenwood', 'obrzeze', 'rynek', 'beverly')
ZIELEN = ('loop', 'obrzeze', 'gold', 'rivernorth', 'oldtown', 'polonia', 'italia', 'zachod', 'zachodb', 'levee', 'chinatown', 'poludnie', 'kenwood', 'beverly', 'miasteczko', 'rynek', 'motory', 'barakowa')
S = 0.5  # krok siatki


def probka(A, x, z):
    return nd.map_coordinates(A, [np.asarray(z, float) - 0.5, np.asarray(x, float) - 0.5], order=1, mode='nearest')


def dp(p, eps):
    """Douglas-Peucker dla łamanej otwartej"""
    p = np.asarray(p, float)
    if len(p) < 3:
        return p
    zost, stos = {0, len(p) - 1}, [(0, len(p) - 1)]
    while stos:
        a, b = stos.pop()
        if b - a < 2:
            continue
        u = p[b] - p[a]
        l = math.hypot(*u)
        q = p[a + 1:b] - p[a]
        o = np.abs(q[:, 0] * u[1] - q[:, 1] * u[0]) / l if l > 1e-6 else np.hypot(q[:, 0], q[:, 1])
        i = int(o.argmax())
        if o[i] > eps:
            zost.add(a + 1 + i)
            stos += [(a, a + 1 + i), (a + 1 + i, b)]
    return p[sorted(zost)]


def kontur(g, poz, x0, z0):
    """największa zamknięta linia g = poz (marching squares), środki komórek co S; zgodnie z ruchem wskazówek albo przeciwnie, bez znaczenia"""
    H, W = g.shape
    m = g > poz
    kr = {}

    def pkt(e):
        (j0, i0), (j1, i1) = e
        t = (poz - g[j0, i0]) / (g[j1, i1] - g[j0, i0] + 1e-12)
        return x0 + (i0 + (i1 - i0) * t + 0.5) * S, z0 + (j0 + (j1 - j0) * t + 0.5) * S
    k = m[:-1, :-1] * 1 + m[:-1, 1:] * 2 + m[1:, 1:] * 4 + m[1:, :-1] * 8
    LIN = {1: 'LG', 2: 'GP', 3: 'LP', 4: 'PD', 5: 'LGPD', 6: 'GD', 7: 'LD', 8: 'DL', 9: 'DG', 10: 'GPDL', 11: 'DP', 12: 'PL', 13: 'PG', 14: 'GL'}
    for j, i in zip(*np.nonzero((k > 0) & (k < 15))):
        E = {'G': ((j, i), (j, i + 1)), 'D': ((j + 1, i), (j + 1, i + 1)), 'L': ((j, i), (j + 1, i)), 'P': ((j, i + 1), (j + 1, i + 1))}
        q = LIN[int(k[j, i])]
        for a in range(0, len(q), 2):
            u, v = E[q[a]], E[q[a + 1]]
            kr.setdefault(u, []).append(v)
            kr.setdefault(v, []).append(u)
    naj, npole = None, 0
    byl = set()
    for s in list(kr):
        if s in byl:
            continue
        petla, c, w = [s], s, None
        byl.add(s)
        while True:
            n = [e for e in kr[c] if e != w and e not in byl]
            if not n:
                break
            w, c = c, n[0]
            byl.add(c)
            petla.append(c)
        if len(petla) < 8:
            continue
        P = np.array([pkt(e) for e in petla])
        pole = abs(np.dot(P[:, 0], np.roll(P[:, 1], 1)) - np.dot(P[:, 1], np.roll(P[:, 0], 1))) / 2
        if pole > npole:
            naj, npole = P, pole
    return naj, npole


class Tlo:
    """wszystko, co zajmuje teren, jako prostokąty: odległość od nich liczy się dokładnie, bez schodków rastra"""
    def __init__(s, D):
        R = []
        for i, b in enumerate(D.b):
            n, w, d = b['n'], b['w'], b['d']
            t, cof = (13.6 if b['st'] in DOMY else 0.0), b.get('cof', 0) or 0
            bok = 9.4 if b['st'] == dz.ST['VILLA'] else 5.4 if b['st'] in (dz.ST['HOUSE'], dz.ST['MANSION']) else 3.4  # tyle ogrodu bierze sobie dom (ulica.c: lots)
            R.append((b['x'], b['z'], w, d, n[0], n[1], 0.5))
            if t:  # podwórko z tyłu zostaje przy domu
                R.append((b['x'] - n[0] * t / 2, b['z'] - n[1] * t / 2, w, d + t, n[0], n[1], 0.7))
                R.append((b['x'], b['z'], w + 2 * bok, d, n[0], n[1], 0.3))
            f = cof + 1.4  # przed drzwiami nic nie staje
            R.append((b['x'] + n[0] * (d + f) / 2, b['z'] + n[1] * (d + f) / 2, w if t else 2.4, f, n[0], n[1], 0.1))
        for b in D.park + D.lot:
            if b['w']:
                R.append((b['x'], b['z'], b['w'], b['d'], b['n'][0], b['n'][1], 0.6))
        for p in D.plac:
            if p['k'] != 'SKWER':
                R.append((p['x'], p['z'], p['w'], p['d'], p['n'][0], p['n'][1], 0.35))
        s.R = np.array(R, float)
        s.r = np.hypot(s.R[:, 2], s.R[:, 3]) / 2

    def odl(s, X, Z):
        cx, cz, r = X.mean(), Z.mean(), math.hypot(np.ptp(X), np.ptp(Z)) / 2
        o = np.full(X.shape, 24.0)
        for x, z, w, d, nx, nz, m in s.R[np.hypot(s.R[:, 0] - cx, s.R[:, 1] - cz) < r + s.r + 9]:
            a = np.abs((X - x) * -nz + (Z - z) * nx) - w / 2
            c = np.abs((X - x) * nx + (Z - z) * nz) - d / 2
            o = np.minimum(o, np.where((a > 0) & (c > 0), np.hypot(np.maximum(a, 0), np.maximum(c, 0)), np.maximum(a, c)) - m)
        return o


def ksztalt(D, T, x, z, w, d, n, zap, inne):
    """pole wolnego miejsca wokół prostokąta: dodatnie w środku skweru, zero na jego brzegu"""
    r = math.hypot(w, d) / 2 + zap + 3
    x0, z0 = math.floor(x - r), math.floor(z - r)
    k = int(math.ceil(2 * r / S))
    X, Z = np.meshgrid(x0 + (np.arange(k) + 0.5) * S, z0 + (np.arange(k) + 0.5) * S)
    wk, dom = probka(D.wk, X, Z) - 0.05, T.odl(X, Z)
    f = np.minimum(np.minimum(wk, -probka(D.sd, X, Z) - 3.4), dom)
    a = np.abs((X - x) * -n[1] + (Z - z) * n[0]) - w / 2 - zap
    c = np.abs((X - x) * n[0] + (Z - z) * n[1]) - d / 2 - zap
    f = np.minimum(f, -np.maximum(a, c))
    f = np.minimum(f, nd.distance_transform_edt(~inne[z0 * 2:z0 * 2 + k, x0 * 2:x0 * 2 + k]) * S - 0.6)
    q = np.hypot(*np.mgrid[-3:4, -3:4]) <= 2.9
    m = nd.binary_opening(np.pad(f > 0, 4), q)[4:-4, 4:-4]
    L, _ = nd.label(m)
    ile = np.bincount(L[(np.maximum(a, c) + zap < 0) & m], minlength=2)
    ile[0] = 0
    if ile.max() < 8:
        return None
    m = nd.binary_fill_holes(L == ile.argmax()) & (f > -0.2)
    k2 = (f > 0) & (dom > 2.6) & (nd.distance_transform_edt(~m) * S < 11)  # ostre czubki między ulicami też należą do skweru
    L, _ = nd.label(k2 | m)
    m |= k2 & (L == L[tuple(np.argwhere(m)[0])])
    g = np.where(nd.binary_dilation(m, iterations=2), f, np.minimum(f, -0.4))
    g = nd.gaussian_filter(g, 0.7)
    return dict(g=np.pad(g, 1, constant_values=-1.0), dom=np.pad(dom, 1, mode='edge'), x0=x0 - S, z0=z0 - S)


def trasa(g, x0, z0, cel):
    """najkrótsze dojścia do punktu cel po siatce co 1 u, omijające brzeg: zwraca funkcję punkt -> łamana"""
    q = g[::2, ::2]
    H, W = q.shape
    kom = lambda x, z: (min(H - 1, max(0, int((z - z0) / S / 2))), min(W - 1, max(0, int((x - x0) / S / 2))))
    s = kom(*cel)
    od, skad, st = {s: 0.0}, {}, [(0.0, s)]
    while st:
        o, c = heapq.heappop(st)
        if o > od[c]:
            continue
        for dj in (-1, 0, 1):
            for di in (-1, 0, 1):
                j, i = c[0] + dj, c[1] + di
                if (dj or di) and 0 <= j < H and 0 <= i < W and q[j, i] > 0.2:
                    v = o + math.hypot(dj, di) * (1 + 2.0 / (q[j, i] + 0.4))
                    if v < od.get((j, i), 1e9):
                        od[(j, i)] = v
                        skad[(j, i)] = c
                        heapq.heappush(st, (v, (j, i)))

    def droga(p):
        c = kom(*p)
        if c not in od:
            c = min(od, key=lambda e: math.hypot(e[0] - c[0], e[1] - c[1]))
        o = []
        while c != s:
            o.append((x0 + (c[1] * 2 + 0.5) * S, z0 + (c[0] * 2 + 0.5) * S))
            c = skad[c]
        return o
    return droga


def wejscia(P, D, srodek, ile):
    """miejsca wejść na obrysie P (zamknięty, gęsty): rogi ulic, a na prostych odcinkach środek"""
    n = len(P)
    ul = probka(D.wk, P[:, 0], P[:, 1]) < 0.75
    if not ul.any():
        return [], 0.0
    kr = np.hypot(*(np.roll(P, -1, 0) - P).T)
    udz = float(kr[ul].sum() / kr.sum())
    s0 = int(np.argmin(ul)) if not ul.all() else 0
    k = max(2, int(3.0 / max(0.1, kr.mean())))
    u, v = P - np.roll(P, k, 0), np.roll(P, -k, 0) - P
    kat = np.abs(np.degrees(np.arctan2(u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0], (u * v).sum(1))))
    kand = []
    i = 0
    while i < n:
        if not ul[(s0 + i) % n]:
            i += 1
            continue
        j = i
        while j < n and ul[(s0 + j) % n]:
            j += 1
        I = [(s0 + q) % n for q in range(i, j)]
        L = kr[I].sum()
        if L > 2.4:
            rog = [q for q in range(len(I)) if kat[I[q]] > 32 and kat[I[q]] >= max(kat[I[max(0, q - k)]:I[max(0, q - k)] + 1].max(initial=0), 0) and all(kat[I[q]] >= kat[I[w]] for w in range(max(0, q - k), min(len(I), q + k + 1)))]
            rog = [q for q in rog if min(kr[I[:q]].sum(), kr[I[q:]].sum()) > 3.0]
            c = np.concatenate([[0], np.cumsum(kr[I])])
            if rog:
                for q in rog:
                    kand.append((3.0 + kat[I[q]] / 90, I[q]))
                t = [0.0] + [c[q] for q in rog] + [L]
                for a, b in zip(t[:-1], t[1:]):
                    if b - a > 26:
                        kand.append((1.0 + (b - a) / 100, I[min(len(I) - 1, int(np.searchsorted(c, (a + b) / 2)))]))
            else:
                m = 1 if L < 13 else 2
                for q in range(m):
                    kand.append((2.0 + L / 100, I[min(len(I) - 1, int(np.searchsorted(c, L * (0.5 if m == 1 else 0.2 + 0.6 * q))))]))
        i = j
    o = []
    for w, i in sorted(kand, reverse=True):
        if all(math.hypot(*(P[i] - P[j])) > 7.5 for j in o) and len(o) < ile:
            o.append(i)
    return [(tuple(P[i]), tuple((lambda q: q / (np.hypot(*q) + 1e-9))(np.array([-(np.roll(P, -k, 0) - np.roll(P, k, 0))[i][1], (np.roll(P, -k, 0) - np.roll(P, k, 0))[i][0]])))) for i in o], udz


def przejscia(P, K, D):
    """skwer w głębi kwartału: wejścia tam, gdzie obok jest wolne przejście, a nie ściana"""
    n = len(P)
    t = np.roll(P, -5, 0) - np.roll(P, 5, 0)
    N = np.stack([-t[:, 1], t[:, 0]], 1) / (np.hypot(t[:, 0], t[:, 1])[:, None] + 1e-9)
    a = lambda A, Q: nd.map_coordinates(A, [(Q[:, 1] - K['z0']) / S - 0.5, (Q[:, 0] - K['x0']) / S - 0.5], order=1, mode='nearest')
    if (a(K['g'], P + N) < a(K['g'], P - N)).mean() > 0.5:
        N = -N
    w = np.minimum(a(K['dom'], P - N * 1.2), a(K['dom'], P - N * 2.4))
    o = []
    for i in np.argsort(-w):
        if w[i] < 0.35 or len(o) > 1:
            break
        if all(math.hypot(*(P[i] - P[j])) > 0.42 * np.ptp(P, 0).max() for j in o):
            o.append(int(i))
    return [(tuple(P[i]), tuple(N[i])) for i in o]


def lagodz(p, ile=2):
    for _ in range(ile):
        p = [p[0]] + [(p[i - 1] * 0.25 + p[i] * 0.5 + p[i + 1] * 0.25) for i in range(1, len(p) - 1)] + [p[-1]]
    return p


def urzadz(D, K, typ, h, log):
    """projekt jednego skweru; zwraca wpis do parki.PARKI i listę odcinków ogrodzenia"""
    g, x0, z0 = K['g'], K['x0'], K['z0']
    P, pole = kontur(g, 0.0, x0, z0)
    if P is None or pole < 12:
        return None
    j, i = np.unravel_index(int(g.argmax()), g.shape)
    r = float(g[j, i])
    # środek: najwięcej miejsca dookoła, a przy remisie bliżej środka ciężkości
    zz, xx = np.nonzero(g > r * 0.86)
    cc = np.argwhere(g > 0).mean(0)
    q = int(np.argmin(np.hypot(zz - cc[0], xx - cc[1])))
    c = np.array([x0 + (xx[q] + 0.5) * S, z0 + (zz[q] + 0.5) * S])
    r = float(g[zz[q], xx[q]])
    bog = typ in BOGATE
    WE, udz = wejscia(P, D, c, 5 if pole > 420 else 4 if pole > 170 else 3)
    al, rz, pol, drz = [], [], [], []
    glab = not WE and r >= 3.0 and pole > 60
    if glab:
        WE = przejscia(P, K, D)
    klin = r < 3.0 or not WE
    naw = 1 if bog or h % 5 == 0 else 0
    hw = 0.95 if pole > 420 else 0.8 if pole > 150 else 0.62
    wciecia = []
    if not klin:
        R = min(4.0 if pole > 700 else 3.1, max(1.35, r * 0.42))
        droga = trasa(g, x0, z0, c)
        petla = pole > 620 and r > 9.5 and h % 3 != 0
        for (p, n) in WE:
            p = np.array(p)
            n = np.array(n)
            wn = lambda e: nd.map_coordinates(g, [[(e[1] - z0) / S - 0.5], [(e[0] - x0) / S - 0.5]], order=1, cval=-9.0)[0]
            if wn(p + n * 1.2) < wn(p - n * 1.2):
                n = -n
            if wn(p + n * 1.2) < 0.4:
                continue
            a = p + n * 2.4
            d = [np.array(e) for e in droga(a)]
            d = [e for e in d if math.hypot(*(e - c)) > R * 0.6 and math.hypot(*(e - p)) > 2.0]
            pr = c - a
            L = math.hypot(*pr)
            t = np.linspace(0, 1, max(3, int(L)))
            wprost = L < 1 or (nd.map_coordinates(g, [(a[1] + pr[1] * t - z0) / S - 0.5, (a[0] + pr[0] * t - x0) / S - 0.5], order=1) > 0.9).all()
            for si in (0.62, 0.5, 0.4, 0.3):  # łuk: wchodzi prosto z chodnika i skręca ku środkowi
                q = p + n * max(2.0, si * math.hypot(*(c - p)))
                B = [p * (1 - e) ** 2 + q * 2 * e * (1 - e) + c * e * e for e in np.linspace(0, 1, 9)]
                luk = all(nd.map_coordinates(g, [[(e[1] - z0) / S - 0.5], [(e[0] - x0) / S - 0.5]], order=1)[0] > 0.9 for e in B[2:])
                if luk:
                    break
            if luk:
                a, d = B[1], [B[3], B[5], B[7]]
                if L < 6:
                    d = [B[4]]
            else:
                d = list(dp(lagodz(d, 3), 0.9)) if len(d) > 2 else d
            w = [p - n * 1.6, p - n * 0.2, a] + [e for e in d if math.hypot(*(e - a)) > 1.6] + [c]
            v = (c - p) / max(1e-6, math.hypot(*(c - p)))
            if glab:
                w = w[1:]
            elif wprost and v @ n > 0.62 and (bog or h & 16):  # od rogu prosto do środka
                w = [p - v * 1.8, p + v * 0.5, c]
            al.append([hw, naw, 6.5 if L > 15 and pole > 420 else 0, [tuple(map(float, e)) for e in w]])
            wciecia.append((p, hw + 0.42))
        al.append([R, naw, 0, [tuple(map(float, c))]])
        zaj = 0  # szesnaście stron placyku: bit = wychodzi tędy alejka, więc nie ma tu ławki
        for w, _, _, p in al[:-1]:
            v = parki.lagodna(p)
            q = v[np.argmin(np.abs(np.hypot(*(v - c).T) - R))] - c
            t = math.atan2(q[0], q[1]) - K['kat']
            for b in range(16):
                if abs((b * math.pi / 8 - t + math.pi) % (2 * math.pi) - math.pi) * R < w + 0.72:
                    zaj |= 1 << b
        mr = int(h >> 5) % 4
        if R <= 2.35:  # na małym placyku fontanna się nie mieści
            mr = 4 + (0, 1, 3, 0)[mr]
        rz.append(('SKWER', float(c[0]), float(c[1]), R * 2, R * 2, (float(np.sin(K['kat'])), float(np.cos(K['kat']))), mr, zaj))
        if petla:  # druga pętla w połowie drogi do brzegu
            Q, _ = kontur(g, max(4.2, r * 0.34), x0, z0)
            if Q is not None and len(Q) > 40:
                Q = dp(np.concatenate([Q, Q[:1]]), 0.5)
                Q = [tuple(map(float, e)) for e in lagodz(list(Q), 1)]
                Q[-1] = Q[0]
                al.append([0.7, 0, 0, Q])
    else:
        r = max(r, 0.1)
        if r > 1.9:
            rz.append(('SKWER', float(c[0]), float(c[1]), 2.4, 2.4, (float(np.sin(K['kat'])), float(np.cos(K['kat']))), 8 + (h % 3 if r > 2.5 else 0)))
    # drzewa wzdłuż brzegu, od strony ścian gęściej niż od ulicy
    Q, _ = kontur(g, 1.45 if r > 2.4 else r * 0.62, x0, z0)
    if Q is not None:
        o, od = 0.0, 2.5 + h % 5
        for a, b in zip(Q, np.roll(Q, -1, 0)):
            o += math.hypot(*(b - a))
            u = probka(D.wk, a[:1], a[1:])[0] < 2.6
            if o > od:
                od = o + (6.6 if u else 5.0) + ((h >> 3) % 7) * 0.25
                if all(math.hypot(*(a - e)) > w + 1.2 for e, w in wciecia) and math.hypot(*(a - c)) > (R + 1.2 if not klin else 1.9):
                    drz.append((float(a[0]), float(a[1]), 1 if (int(a[0]) * 7 + int(a[1]) * 3) % 9 == 0 else 0, 0.80 + 0.05 * ((int(a[0]) * 5 + int(a[1])) % 7) + (0.12 if pole > 300 else 0)))
    # ogrodzenie: bogate dzielnice mają kute płotki od ulicy, zwykłe żywopłot, część skwerów tylko krawężnik
    los = h >> 7 & 7
    if glab:
        bog, los = False, 7
    FU, FS = (3, 2) if bog else (2, 2) if los < 4 else (4, 2) if los < 5 else (0, 2) if los < 7 else (0, 0)
    if klin and r < 2.2:
        FU, FS = (0, 0)
    if klin and udz < 0.25 and pole < 160:
        return None
    pl = []
    Q, _ = kontur(g, 0.34, x0, z0)
    if Q is not None and (FU or FS):
        # tnij na odcinki jednego rodzaju, z przerwami na wejścia
        rodz = []
        W_ = probka(D.wk, Q[:, 0], Q[:, 1])
        for a, w in zip(Q, W_):
            f = FU if w < 1.0 else FS
            if any(math.hypot(*(a - e)) < v for e, v in wciecia):
                f = 0
            rodz.append(f)
        rodz = np.array(rodz)
        n = len(Q)
        s0 = next((q for q in range(n) if rodz[q] != rodz[q - 1]), 0)
        q = 0
        while q < n:
            f = rodz[(s0 + q) % n]
            e = q
            while e < n and rodz[(s0 + e) % n] == f:
                e += 1
            if f and e - q > 1:
                I = [(s0 + t) % n for t in range(q, min(e + (1 if e < n or s0 == 0 and False else 0), n))]
                if e - q == n:
                    I.append(I[0])
                L = dp(Q[I], 0.28)
                k = [L[0]]  # bez króciutkich odcinków w narożnikach: zostawałyby po nich szpary
                for a in L[1:-1]:
                    if math.hypot(*(a - k[-1])) > 0.6 and math.hypot(*(a - L[-1])) > 0.6:
                        k.append(a)
                L = np.array(k + [L[-1]])
                for nr, (a, b) in enumerate(zip(L[:-1], L[1:])):
                    l = math.hypot(*(b - a))
                    if l > 0.1:
                        u = (b - a) / l
                        wolny = nr == 0 and e - q < n  # tylko początek łańcucha jest wolny; pozostałe łączenia zasłania sąsiad
                        pl.append(('PLOT', float((a[0] + b[0]) / 2), float((a[1] + b[1]) / 2), float(l + (0 if f == 2 else 0.10)), 0.5, (float(u[1]), float(-u[0])), int(f), 0 if wolny else 1))
            q = e
    # rabaty na trawnikach między alejkami
    if not klin and pole > 120:
        xx, zz = np.meshgrid(x0 + (np.arange(g.shape[1]) + 0.5) * S, z0 + (np.arange(g.shape[0]) + 0.5) * S)
        o = np.minimum(g, np.hypot(xx - c[0], zz - c[1]) - R - 0.2)
        for t in drz:
            o = np.minimum(o, np.hypot(xx - t[0], zz - t[1]) + 0.3)
        for w, _, _, p in al:
            p = [np.array(e) for e in p]
            for a, b in zip(p[:-1], p[1:]):
                u = b - a
                t = np.clip(((xx - a[0]) * u[0] + (zz - a[1]) * u[1]) / max(1e-9, u @ u), 0, 1)
                o = np.minimum(o, np.hypot(xx - a[0] - u[0] * t, zz - a[1] - u[1] * t) - w)
        for q in range(5 if pole > 420 else 3):
            j, i = np.unravel_index(int(o.argmax()), o.shape)
            m = float(o[j, i])
            if m < 2.1:
                break
            e = np.array([x0 + (i + 0.5) * S, z0 + (j + 0.5) * S])
            v = c - e
            v = v / max(1e-6, math.hypot(*v))
            if m > 6.3 and q == 0 and h % 2:
                rz.append(('PLACZABAW', float(e[0]), float(e[1]), 10.0, 9.0, (float(v[0]), float(v[1])), 0))
                pol.append((float(e[0]), float(e[1]), 6.5))
                o = np.minimum(o, np.hypot(xx - e[0], zz - e[1]) - 7.0)
            else:
                rz.append(('SKWER', float(e[0]), float(e[1]), 2.2, 2.2, (float(v[0]), float(v[1])), 8, h >> q & 1))
                o = np.minimum(o, np.hypot(xx - e[0], zz - e[1]) - 4.2)
    return dict(nazwa='Skwer', gr=[[tuple(e) for e in dp(np.concatenate([P, P[:1]]), 0.12)]], al=[tuple(e) for e in al], rz=rz, pol=pol, gaj=0.10 if pole > 300 else 0.0, wierzby=False, drz=drz, pole=pole, typ=typ, klin=klin, r=r), pl


def zajmij(D, K, nr, inne):
    """obszar skweru na rastry: zieleń, park i zajęty teren"""
    g, x0, z0 = K['g'], K['x0'], K['z0']
    i0, j0 = int(round(x0 / S)), int(round(z0 / S))
    m = g > 0
    O = D.id[j0:j0 + m.shape[0], i0:i0 + m.shape[1]]
    O[m & (O == 0)] = -9500
    inne[j0:j0 + m.shape[0], i0:i0 + m.shape[1]] |= m
    zz, xx = np.nonzero(nd.binary_dilation(m, iterations=4) & ((O == 0) | (O == -9500)))
    D.skm[(zz + j0) // 2, (xx + i0) // 2] = True
    zz, xx = np.nonzero(m)
    D.parkm[(zz + j0) // 2, (xx + i0) // 2] = nr


def zbuduj(D, W, H, log=print):
    """zamienia prostokątne skwery z place.znajdz na dopasowane i wypełnia zielenią kliny między ulicami"""
    stare = [(i, p) for i, p in enumerate(D.plac) if p['k'] == 'SKWER']
    nowe = np.zeros(len(D.plac) + 1, np.int32)  # numery działek po wyjęciu starych skwerów
    ile = 0
    for i, p in enumerate(D.plac):
        if p['k'] != 'SKWER':
            ile += 1
            nowe[i + 1] = -7000 - ile
    m = (D.id <= -7001) & (D.id >= -7000 - len(D.plac))
    D.id[m] = nowe[-7000 - D.id[m]]
    D.plac = [p for p in D.plac if p['k'] != 'SKWER']
    D.skm = np.zeros((H, W), bool)
    D.ploty = []
    T = Tlo(D)
    inne = (D.id == -5000) | (D.id == -9500)
    n0 = len(parki.PARKI)
    st = dict(skwery=0, kliny=0, plot=0)

    def dodaj(x, z, w, d, n, zap, klin_ok):
        K = ksztalt(D, T, x, z, w, d, n, zap, inne)
        if K is None:
            return None
        if (K['g'] > 0).sum() * S * S > 1500 and zap > 5:
            K = ksztalt(D, T, x, z, w, d, n, 5.0, inne)
        if K is None:
            return None
        K['kat'] = math.atan2(n[0], n[1])
        h = (int(x * 2) * 7919 + int(z * 2) * 104729) >> 3 & 0x7FFFFFFF
        h = (h * 2654435761 >> 9) & 0xFFFFFF
        typ = D.typ[int(z), int(x)]
        U = urzadz(D, K, typ, h, log)
        if U is None or (U[0]['klin'] and not klin_ok):
            return None
        k, pl = U
        parki.PARKI.append(k)
        zajmij(D, K, len(parki.PARKI), inne)
        D.ploty += pl
        st['kliny' if k['klin'] else 'skwery'] += 1
        st['plot'] += len(pl)
        return k
    for i, p in sorted(stare, key=lambda t: float(probka(D.wk, [t[1]['x']], [t[1]['z']])[0])):  # najpierw te przy ulicy: im należy się narożnik
        dodaj(p['x'], p['z'], p['w'], p['d'], p['n'], 15.0 if probka(D.wk, *(np.array([p['x'], p['z']]) + p['n'] * (p['d'] / 2 + 3))[:, None])[0] < 6 else 3.0, True)
    # kliny: resztki przy samej ulicy, których żadna prostokątna działka nie wypełni
    wol = (D.id == 0) & (nd.zoom(D.wk, 2, order=0) > 0.0) & (nd.zoom(D.sd, 2, order=0) < -4.0)
    q = np.hypot(*np.mgrid[-4:5, -4:5]) <= 3.3
    wol = nd.binary_opening(wol, q)
    L, n = nd.label(wol)
    ob = nd.find_objects(L)
    pol = np.bincount(L.ravel(), minlength=n + 1)
    ul = nd.zoom(D.wk, 2, order=0) < 1.0
    for i, o in enumerate(ob):
        a = pol[i + 1] * S * S
        if a < 24 or a > 900:
            continue
        zz, xx = np.nonzero(L[o] == i + 1)
        z0, x0 = o[0].start, o[1].start
        M = L[max(0, z0 - 1):o[0].stop + 1, max(0, x0 - 1):o[1].stop + 1] == i + 1
        br = M & ~nd.binary_erosion(M)
        u = ul[max(0, z0 - 1):o[0].stop + 1, max(0, x0 - 1):o[1].stop + 1]
        if (br & u).sum() < 0.55 * br.sum():
            continue
        x, z = (xx.mean() + x0 + 0.5) * S, (zz.mean() + z0 + 0.5) * S
        if D.typ[int(z), int(x)] not in ZIELEN:
            continue
        w, d = (np.ptp(xx) + 1) * S, (np.ptp(zz) + 1) * S
        dodaj(x, z, w, d, np.array([0.0, 1.0]), 1.0, True)
    log('skwery dopasowane: %d, kliny zieleni: %d, odcinków ogrodzenia %d' % (st['skwery'], st['kliny'], st['plot']))
    return n0
