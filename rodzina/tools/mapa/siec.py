# Sieć ulic dla projektanta mapy: ulica to nazwana linia z profilem, a skrzyżowania, odcinki i mosty wynikają z geometrii.
# Jednostka = 1,9 m; x na wschód, z na południe.
import math
import numpy as np

# profil: pasy w jedną stronę, szerokość pasa, zatoka postojowa, pas zieleni, chodnik, pobocze
PROFILE = {
    'N': dict(lanes=0, lane=3.0, park=0.0, med=0.0, walk=0.0, sh=0.0),   # zaułek: jeden wspólny pas
    'S': dict(lanes=1, lane=1.7, park=1.15, med=0.0, walk=2.0, sh=0.0),  # ulica mieszkaniowa
    'M': dict(lanes=1, lane=2.1, park=1.25, med=0.0, walk=2.6, sh=0.0),  # główna, z tramwajem mieści się w pasach
    'B': dict(lanes=2, lane=1.75, park=1.25, med=0.0, walk=3.0, sh=0.0), # aleja czteropasmowa
    'P': dict(lanes=2, lane=1.75, park=0.0, med=2.4, walk=2.6, sh=0.0),  # bulwar z pasem zieleni
    'H': dict(lanes=2, lane=1.85, park=0.0, med=0.9, walk=0.0, sh=0.7),  # szosa nad jeziorem
    'R': dict(lanes=1, lane=1.8, park=0.0, med=0.0, walk=0.0, sh=0.8),   # szosa za miastem
    'G': dict(lanes=0, lane=2.9, park=0.0, med=0.0, walk=0.0, sh=0.5),   # droga gruntowa
    'D': dict(lanes=1, lane=2.2, park=0.6, med=0.0, walk=1.3, sh=0.0),   # przemysłowa
}
PORDER = 'NSMBPHRGD'


def half(p):
    q = PROFILE[p]
    return q['med'] / 2 + (q['lanes'] * q['lane'] if q['lanes'] else q['lane'] / 2) + q['park']


def full(p):
    q = PROFILE[p]
    return half(p) + q['walk'] + q['sh']


def lagodna(pts, r=40.0):
    """łamana z zaokrąglonymi wierzchołkami (proste i łuki, jak w prawdziwej drodze)"""
    P = [np.array(p[:2], float) for p in pts]
    if len(P) < 3 or r <= 0:
        return np.array(P)
    out = [P[0]]
    for i in range(1, len(P) - 1):
        a, b, c = P[i - 1], P[i], P[i + 1]
        u, v = a - b, c - b
        lu, lv = np.hypot(*u), np.hypot(*v)
        u, v = u / lu, v / lv
        th = math.acos(max(-1, min(1, float(u @ v))))
        if th > 3.10:
            out.append(b)
            continue
        t = min(r / math.tan(th / 2), lu * 0.48, lv * 0.48)
        rr = t * math.tan(th / 2)
        p0, p1 = b + u * t, b + v * t
        m = u + v
        m = m / np.hypot(*m)
        o = b + m * (rr / math.sin(th / 2))
        a0, a1 = math.atan2(*(p0 - o)[::-1]), math.atan2(*(p1 - o)[::-1])
        d = (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
        n = max(2, int(abs(d) * rr / 2.5) + 1, int(abs(d) / 0.12) + 1)
        for k in range(n + 1):
            q = a0 + d * k / n
            out.append(o + rr * np.array([math.cos(q), math.sin(q)]))
    out.append(P[-1])
    return np.array(out)


def krzywa(pts, step=3.0):
    """krzywa Catmulla-Roma przez punkty: drogi widokowe i serpentyny"""
    P = np.array([p[:2] for p in pts], float)
    out = []
    for k in range(len(P) - 1):
        p0, p1, p2, p3 = P[max(k - 1, 0)], P[k], P[k + 1], P[min(k + 2, len(P) - 1)]
        n = max(2, int(np.hypot(*(p2 - p1)) / step))
        for q in range(n):
            t = q / n
            out.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    out.append(P[-1])
    return np.array(out)


def dlugosci(L):
    return np.r_[0, np.cumsum(np.hypot(*np.diff(L, axis=0).T))]


def punkt(L, S, s):
    s = max(0.0, min(float(S[-1]), s))
    i = min(max(int(np.searchsorted(S, s, side='right')) - 1, 0), len(L) - 2)
    d = S[i + 1] - S[i]
    return L[i] + (L[i + 1] - L[i]) * ((s - S[i]) / d if d > 1e-9 else 0)


def kierunek(L, S, s):
    i = min(max(int(np.searchsorted(S, s, side='right')) - 1, 0), len(L) - 2)
    d = L[i + 1] - L[i]
    return d / (np.hypot(*d) + 1e-12)


def odcinek(L, S, a, b):
    i = [k for k in range(len(L)) if a + 0.05 < S[k] < b - 0.05]
    return np.array([punkt(L, S, a)] + [L[k] for k in i] + [punkt(L, S, b)])


def rzut(L, S, p):
    """najbliższy punkt linii: (odległość, położenie)"""
    a, d = L[:-1], np.diff(L, axis=0)
    l2 = (d ** 2).sum(1) + 1e-12
    t = np.clip(((p - a) * d).sum(1) / l2, 0, 1)
    q = a + d * t[:, None]
    e = np.hypot(*(p - q).T)
    k = int(e.argmin())
    return float(e[k]), float(S[k] + t[k] * math.sqrt(l2[k]))


class Siec:
    def __init__(self):
        self.ul = []      # ulice
        self.nodes = []   # dict(x, z, sig)
        self.edges = []   # dict(a, b, prof, name, pts, most, ul)
        self.uwagi = []

    def ulica(self, name, prof, *pts, r=40.0, wid=False, poziom=0, most=False, szyny=False, el=False, wolne=False):
        """r = promień łuków; wid = krzywa widokowa; most = wolno jej przekraczać wodę; poziom = 1: wiadukt nad innymi;
        szyny = tory tramwajowe; el = nad jezdnią biegnie kolej; wolne = końce nie szukają innych ulic"""
        L = krzywa(pts) if wid else lagodna(pts, r)
        self.ul.append(dict(name=name, prof=prof, L=L, S=dlugosci(L), poziom=poziom, most=most, szyny=szyny, el=el, wolne=wolne, w=[]))
        return self.ul[-1]

    def pion(self, name, prof, x, z0, z1, **k):
        return self.ulica(name, prof, (x, z0), (x, z1), **k)

    def poziom(self, name, prof, z, x0, x1, **k):
        return self.ulica(name, prof, (x0, z), (x1, z), **k)

    # ------------------------------------------------------------ woda: ulice bez mostu urywają się przed brzegiem
    def przetnij_woda(self, woda, zapas=5.0):
        """woda(x, z) -> odległość od brzegu (>0 w wodzie)"""
        nowe = []
        for u in self.ul:
            s = np.arange(0, u['S'][-1] + 1.0, 1.0)
            s[-1] = u['S'][-1]
            P = np.array([punkt(u['L'], u['S'], q) for q in s])
            mokro = woda(P[:, 0], P[:, 1]) > -(0 if u['most'] else zapas)
            if not mokro.any() or u['most'] or u['poziom']:
                nowe.append(u)
                continue
            i = 0
            while i < len(s):
                if mokro[i]:
                    i += 1
                    continue
                j = i
                while j + 1 < len(s) and not mokro[j + 1]:
                    j += 1
                if s[j] - s[i] > 24:
                    L = odcinek(u['L'], u['S'], s[i], s[j])
                    v = dict(u, L=L, S=dlugosci(L), w=[])
                    nowe.append(v)
                i = j + 1
        self.ul = nowe

    # ------------------------------------------------------------ skrzyżowania
    def _wezel(self, p, blisko=4.0):
        for i, n in enumerate(self.nodes):
            if (n['x'] - p[0]) ** 2 + (n['z'] - p[1]) ** 2 < blisko * blisko:
                return i
        self.nodes.append(dict(x=float(p[0]), z=float(p[1]), sig=0))
        return len(self.nodes) - 1

    def zbuduj(self, dociag=14.0):
        U = self.ul
        # 1. końce ulic dociągamy do sąsiednich (skrzyżowanie w kształcie T): najpierw do ulicy, która biegnie dalej, dopiero potem do cudzego końca
        for i, u in enumerate(U):
            if u['wolne']:
                continue
            for end in (0, -1):
                p = u['L'][end]
                best = None
                for j, v in enumerate(U):
                    if i == j or v['poziom'] != u['poziom']:
                        continue
                    if p[0] < v['L'][:, 0].min() - dociag or p[0] > v['L'][:, 0].max() + dociag or p[1] < v['L'][:, 1].min() - dociag or p[1] > v['L'][:, 1].max() + dociag:
                        continue
                    d, s = rzut(v['L'], v['S'], p)
                    kon = s < 1 or s > v['S'][-1] - 1
                    if d < dociag and (best is None or (kon, d) < best[:2]):
                        best = (kon, d, punkt(v['L'], v['S'], s))
                if best is not None and best[1] > 1e-6:
                    u['L'] = u['L'].copy()
                    u['L'][end] = best[2]
                    u['S'] = dlugosci(u['L'])
        # 2. przecięcia
        for i, u in enumerate(U):
            for j in range(i + 1, len(U)):
                v = U[j]
                if u['poziom'] != v['poziom']:
                    continue
                if u['L'][:, 0].min() > v['L'][:, 0].max() + 1 or v['L'][:, 0].min() > u['L'][:, 0].max() + 1 or u['L'][:, 1].min() > v['L'][:, 1].max() + 1 or v['L'][:, 1].min() > u['L'][:, 1].max() + 1:
                    continue
                self._przeciecia(u, v)
        for i, u in enumerate(U):
            for end, s0 in ((0, 0.0), (-1, float(u['S'][-1]))):
                p = u['L'][end]
                n = self._wezel(p)
                u['w'].append((s0, n))
                for j, v in enumerate(U):  # koniec leży na innej ulicy: tam jest skrzyżowanie, choćby linie minęły się o włos
                    if i == j or v['poziom'] != u['poziom'] or not (v['L'][:, 0].min() - 2 < p[0] < v['L'][:, 0].max() + 2 and v['L'][:, 1].min() - 2 < p[1] < v['L'][:, 1].max() + 2):
                        continue
                    d, s = rzut(v['L'], v['S'], p)
                    if d < 1.5:
                        v['w'].append((s, n))
        # 3. odcinki
        for k, u in enumerate(U):
            w = sorted(u['w'])
            t = []
            for s, n in w:
                if t and t[-1][1] == n:
                    continue
                t.append((s, n))
            for (s0, a), (s1, b) in zip(t, t[1:]):
                L = odcinek(u['L'], u['S'], s0, s1)
                L[0] = (self.nodes[a]['x'], self.nodes[a]['z'])
                L[-1] = (self.nodes[b]['x'], self.nodes[b]['z'])
                if any(e['a'] == a and e['b'] == b or e['a'] == b and e['b'] == a for e in self.edges if abs(dlugosci(e['pts'])[-1] - dlugosci(L)[-1]) < 3):
                    continue  # dwie ulice biegną tym samym śladem
                self.edges.append(dict(a=a, b=b, prof=u['prof'], name=u['name'], pts=L, len=float(dlugosci(L)[-1]), ul=k, poziom=u['poziom'], szyny=u['szyny'], el=u['el'], most=0))
        self._sprzataj()

    def _przeciecia(self, u, v):
        A, B = u['L'], v['L']
        a0, da = A[:-1], np.diff(A, axis=0)
        b0, db = B[:-1], np.diff(B, axis=0)
        X = da[:, None, 0] * db[None, :, 1] - da[:, None, 1] * db[None, :, 0]
        r = b0[None] - a0[:, None]
        with np.errstate(divide='ignore', invalid='ignore'):
            t = (r[..., 0] * db[None, :, 1] - r[..., 1] * db[None, :, 0]) / X
            s = (r[..., 0] * da[:, None, 1] - r[..., 1] * da[:, None, 0]) / X
        e = 1e-6
        hit = np.argwhere((np.abs(X) > 1e-9) & (t >= -e) & (t <= 1 + e) & (s >= -e) & (s <= 1 + e))
        for i, j in hit:
            p = a0[i] + da[i] * t[i, j]
            n = self._wezel(p)
            u['w'].append((float(u['S'][i] + t[i, j] * np.hypot(*da[i])), n))
            v['w'].append((float(v['S'][j] + s[i, j] * np.hypot(*db[j])), n))

    def _zlej(self, d=24.0):
        """skrzyżowania bliżej niż d stają się jednym; końce odcinków dosuwają się łagodnie"""
        waga = lambda e: PORDER.index(e['prof']) if e['prof'] in 'NSMBP' else 2
        while True:
            c = [(e['len'], i) for i, e in enumerate(self.edges) if e['len'] < d and e['a'] != e['b']]
            if not c:
                break
            _, i = min(c)
            e = self.edges.pop(i)
            a, b = e['a'], e['b']
            wa = max([waga(q) for q in self.edges if a in (q['a'], q['b'])] + [0])
            wb = max([waga(q) for q in self.edges if b in (q['a'], q['b'])] + [0])
            A, B = self.nodes[a], self.nodes[b]
            t = 0.5 if wa == wb else 0.0 if wa > wb else 1.0
            x, z = A['x'] + (B['x'] - A['x']) * t, A['z'] + (B['z'] - A['z']) * t
            for n in (a, b):
                N = self.nodes[n]
                v = np.array([x - N['x'], z - N['z']])
                for q in self.edges:
                    for k in (0, 1):
                        if q['ab'[k]] != n:
                            continue
                        P = q['pts'].copy() if k == 0 else q['pts'][::-1].copy()
                        S = dlugosci(P)
                        g = min(45.0, S[-1] * 0.9)
                        ss = sorted(set(list(S) + [g * j / 6 for j in range(7)]))
                        P = np.array([punkt(P, S, u) + v * (1 - min(1, u / g)) ** 2 * (1 + 2 * min(1, u / g)) for u in ss])
                        P = P if k == 0 else P[::-1]
                        q['pts'] = P
                        q['len'] = float(dlugosci(P)[-1])
                N['x'], N['z'] = x, z
            for q in self.edges:
                if q['a'] == b:
                    q['a'] = a
                if q['b'] == b:
                    q['b'] = a
            self.edges = [q for q in self.edges if q['a'] != q['b'] or q['len'] > 60]

    def _sprzataj(self):
        self._zlej()
        """węzeł z dwoma odcinkami tej samej ulicy to nie skrzyżowanie: łączymy je w jeden"""
        while True:
            inc = [[] for _ in self.nodes]
            for i, e in enumerate(self.edges):
                inc[e['a']].append(i)
                inc[e['b']].append(i)
            zm = False
            for n, l in enumerate(inc):
                if len(l) != 2 or l[0] == l[1]:
                    continue
                e, f = self.edges[l[0]], self.edges[l[1]]
                if e['ul'] != f['ul'] or e['prof'] != f['prof']:
                    continue
                P = e['pts'] if e['b'] == n else e['pts'][::-1]
                Q = f['pts'] if f['a'] == n else f['pts'][::-1]
                a = e['a'] if e['b'] == n else e['b']
                b = f['b'] if f['a'] == n else f['a']
                if a == b:
                    continue
                L = np.vstack([P, Q[1:]])
                self.edges[l[0]] = dict(e, a=a, b=b, pts=L, len=float(dlugosci(L)[-1]))
                del self.edges[l[1]]
                zm = True
                break
            if not zm:
                break
        uzyte = sorted({e['a'] for e in self.edges} | {e['b'] for e in self.edges})
        m = {o: i for i, o in enumerate(uzyte)}
        self.nodes = [self.nodes[o] for o in uzyte]
        for e in self.edges:
            e['a'], e['b'] = m[e['a']], m[e['b']]
        for i, n in enumerate(self.nodes):
            n['inc'] = []
        for i, e in enumerate(self.edges):
            self.nodes[e['a']]['inc'].append((i, 0))
            self.nodes[e['b']]['inc'].append((i, 1))
        for i, n in enumerate(self.nodes):
            K = []
            for (e, d) in n['inc']:
                P = self.edges[e]['pts'] if d == 0 else self.edges[e]['pts'][::-1]
                S = dlugosci(P)
                v = punkt(P, S, min(6.0, S[-1] * 0.5)) - P[0]
                K.append(math.atan2(v[1], v[0]))
            K.sort()
            for a, b in zip(K, K[1:] + [K[0] + 2 * math.pi] if K else []):
                if b - a < math.radians(28) and len(K) > 1:
                    self.uwagi.append('ostry kąt %.0f° przy (%.0f, %.0f): %s' % (math.degrees(b - a), n['x'], n['z'], ', '.join(sorted({self.edges[e]['name'] for e, _ in n['inc']}))))
        for e in self.edges:
            if e['len'] < 14:
                self.uwagi.append('krótki odcinek %.1f: %s przy (%.0f, %.0f)' % (e['len'], e['name'], *e['pts'][0]))
