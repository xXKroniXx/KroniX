"""Szafa: męskie ubrania jako osobne, całe części. Koszula ma kołnierz, mankiety i plisę, kamizelka plecy, marynarka obie poły;
każdą da się nosić samą albo pod następną.

Część ma do trzech układów o tych samych trójkątach: 0 = na wierzchu, 1 = pod kamizelką, 2 = pod marynarką albo płaszczem
(materiał leży wtedy płasko na ciele, więc nic nie wystaje i sylwetka nie grubieje). Dla każdej pary (spodnia, wierzchnia) policzone jest,
których trójkątów spodniej na pewno nie widać i jaki cień rzuca na nią wierzchnia. Składa to gra (kx_wear), więc każde zestawienie działa.
"""
import copy

import numpy as np
import trimesh
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from scipy.spatial import cKDTree

import tailor as T
from tailor import (BLACK, F_FINE, F_LEATHER, F_MAIN, F_METAL, F_PLAIN, METAL, PANTS, SHIRT, TIE, TOP, TOP2, WHITE, Out, Tailor, cut_v, gauss, smooth)
from body import FORE_L, FORE_R, HAND_L, HAND_R, HEAD, JAW, LID, SHIN_L, SHIN_R

COAT = 18  # barwa płaszcza (marynarka pod nim ma swoją)

# nazwa: (miejsce na ciele, kolejność od ciała, warstwa w głębi obrazu)
SKORA, BUTY, NOGI, KOSZULA, SZYJA, SZELKI, KAMIZELKA, MARYNARKA, DODATEK, PLASZCZ = range(10)
CZESCI = {
    'skora': (SKORA, 0, 0), 'buty': (BUTY, 1, 2), 'getry': (DODATEK, 2, 3), 'spodnie': (NOGI, 4, 4),
    'kosz': (KOSZULA, 3, 3), 'koszo': (KOSZULA, 3, 3), 'koszn': (KOSZULA, 3, 3), 'koszr': (KOSZULA, 3, 3), 'koszro': (KOSZULA, 3, 3), 'golf': (KOSZULA, 3, 3),
    'pas': (DODATEK, 5, 5), 'krawat': (SZYJA, 6, 6), 'muszka': (SZYJA, 6, 9), 'chustka': (SZYJA, 6, 7), 'szalik': (SZYJA, 6, 9),
    'szelki': (SZELKI, 7, 6), 'ogr': (SZELKI, 7, 7), 'kam': (KAMIZELKA, 8, 8), 'dewizka': (DODATEK, 9, 9), 'fartuch': (DODATEK, 9, 9),
    'mar': (MARYNARKA, 10, 10), 'mar2': (MARYNARKA, 10, 10), 'marr': (MARYNARKA, 10, 10), 'posz': (DODATEK, 11, 11), 'poszk': (DODATEK, 11, 11),
    'plaszcz': (PLASZCZ, 12, 12), 'plaszczp': (PLASZCZ, 12, 12), 'bosmanka': (PLASZCZ, 12, 12), 'szata': (PLASZCZ, 12, 12),
}
GORNE = ('mar', 'mar2', 'marr', 'plaszcz', 'plaszczp', 'bosmanka', 'szata')


def uklad(w, z):
    """w którym układzie jest część w, gdy na wierzchu leży z"""
    return 2 if z in GORNE else 1 if z in ('kam', 'ogr') else 0


class Czesc:
    """st: do trzech zbieraczy o tej samej budowie; wolne: maska punktów, które celowo leżą na wierzchu (kołnierz na kamizelce)"""

    def __init__(self, st, wolne, ark=None):
        self.st, self.wolne, self.ark = st, wolne, ark  # ark: ile pierwszych punktów to arkusz materiału, reszta (guziki, kieszenie) jest na nim naszyta

    def at(self, u):
        return self.st[min(u, len(self.st) - 1)] if len(self.st) != 2 or u != 1 else self.st[0]


class Szafa:
    def __init__(self, b, seed=3):
        self.t = Tailor(b, seed=seed)
        self.k, self.b, self.seed = self.t.k, b, seed
        self.ctx, self.out = {}, {}
        t, k = self.t, self.k
        t.neck_probe()
        self.top = t.yneck + 0.006 * k
        self.yv = t.yhip + 0.104 * k   # dół wycięcia marynarki
        self.ykam = t.ysh - 0.072 * k  # dół wycięcia kamizelki
        self.ypasa = t.ytal  # góra spodni
        self.ypas = t.ytal - 0.016 * k
        self.vo = (t.yneck - 0.062 * k, t.yneck + 0.0045 * k, 0.0200 * k, 1)  # rozpięcie koszuli pod szyją

    # ---- pomoc
    def szyj(self, nazwa, *kroki):
        """kroki: po jednej funkcji na układ; każda dostaje pusty zbieracz w self.t.o. Zwraca Czesc"""
        st, wolne = [], None
        for f in kroki:
            self.t.o, self.w = Out(), []
            f()
            o = self.t.o
            n, ark = o.n, len(o.P[0])
            o.done()
            w = np.zeros(n, bool)
            for a, e in self.w:
                w[a:e] = True
            if st:
                assert len(o.P) == len(st[0].P) and all(len(a) == len(c) for a, c in zip(o.F, st[0].F)), f'{nazwa}: inna siatka w drugim układzie'
                o.F = st[0].F
            else:
                wolne = w
            st.append(o)
        self.out[nazwa] = Czesc(st, wolne, ark if CZESCI[nazwa][0] in (KOSZULA, KAMIZELKA, MARYNARKA, PLASZCZ) else None)
        return self.out[nazwa]

    def wolno(self, f, *a, **kw):
        """to, co uszyje f, leży na wierzchu następnej warstwy, a nie pod nią"""
        n = self.t.o.n
        r = f(*a, **kw)
        self.w.append((n, self.t.o.n))
        return r

    STAN = ('linen', 'wsrc', '_ly', '_ll', '_jy', '_jl', 'ty', 'tcz', 'cloth')

    def zapisz(self, nazwa):
        self.ctx[nazwa] = {a: getattr(self.t, a) for a in self.STAN if hasattr(self.t, a)}

    def wez(self, nazwa):
        for a, v in self.ctx[nazwa].items():
            setattr(self.t, a, v)
        return self.t.linen[2]

    def plaska(self, g, off=0.0022, hull=0.0028, dol=None):
        """ten sam kawałek przyłożony do ciała: gładki, bez naddatku"""
        from szata import body_sdf
        t, k = self.t, self.k
        q = copy.copy(g)
        sd = body_sdf(t, (t.G[:, [HAND_L, HAND_R]].sum(1) < 0.99) & (t.G[:, [HEAD, JAW, LID]].sum(1) < 0.99), 'cale')
        q.P = sd.wrap(g.P, off, it=16)
        q.taut(sd, off, it=24)
        a = g.arm.max(1)
        q.hull(lambda y: hull, smooth(t.ysh - 0.02 * k, t.ysh - 0.07 * k, q.P[:, 1]) * (1 - smooth(0.2, 0.5, a)), dol=dol)
        return q.P

    # ---- koszule
    def plotno(self, nazwa, sleeves):
        """samo ułożenie materiału: raz na długość rękawa; g.P swobodnie, g.Pp płasko"""
        t, k = self.t, self.k
        p = t.b.piv
        arm, fore = np.linalg.norm(p[T.ARM_L] - p[FORE_L]), np.linalg.norm(p[FORE_L] - p[HAND_L])

        def hak(g):
            g.Pp = self.plaska(g)
            return 0.0
        end, R = (arm + fore - 0.012, (0.0340, 0.0330, 0.0296, 0.0252)) if sleeves == 'long' else (arm + 0.030 * k, (0.0340, 0.0330, 0.0300, 0.0284))
        if nazwa == 'golf':
            end, R = arm + fore - 0.004, (0.0310, 0.0290, 0.0262, 0.0215)
        g = T.upper(t, SHIRT, F_FINE, t.ytal - 0.025 * k, 0.0030, 0.0020, R=R, end=end, hull=lambda y: 0.0070, lv=1.065, lu=1.035, anc=(30, 3, 3), neck=(0.004, 0.012), seed=self.seed, bend=5e-9, tuck=True, w0=hak)
        g.extra = (*g.extra, 'Pp')
        w = smooth(self.ypasa + 0.034 * k, self.ypasa + 0.002 * k, g.P[:, 1])[:, None]  # dół wpuszczony w spodnie, nad paskiem materiał się wypuszcza
        g.P = g.P * (1 - w) + g.Pp * w
        return g

    def otwor(self, P):
        """wycięcie kamizelki na rękaw: gładki owal, 1 = brzeg"""
        t, k = self.t, self.k
        yc, xc = t.ysh - 0.018 * k, t.xsh + 0.012 * k
        return np.hypot(np.minimum(np.abs(P[:, 0]) - xc, 0) / (0.0335 * k), (P[:, 1] - yc) / np.where(P[:, 1] > yc, 0.080 * k, 0.046 * k))

    def koszula(self, nazwa, g0, sleeves, op=False, nad=False):
        t, k = self.t, self.k
        p = t.b.piv
        g0 = copy.copy(g0)
        golf = nazwa == 'golf'
        if op:
            cut_v(t, g0, self.vo)
        U = []
        for u in (0, 1, 2):
            g = copy.copy(g0)
            w = {0: 0.0, 1: smooth(0.72, 0.96, self.otwor(g0.P)) * (g0.arm.max(1) < 0.6), 2: 1.0}[u]
            g.P = g0.P * (1 - np.reshape(w, (-1, 1))) + g0.Pp * np.reshape(w, (-1, 1))
            g.chart(t.ytal - 0.025 * k, t.yneck - 0.002 * k)
            t.linen = g.P.copy(), g.T.copy(), g.sf
            self.zapisz((nazwa, u))
            U.append(g)
        memo = {}

        def uszyj(u):
            def f():
                g = U[u]
                sf = self.wez((nazwa, u))
                g.emit(SHIRT, F_PLAIN if golf else F_FINE, (7600, 1300, 270), lip=0.0018, memo=memo)
                if golf:
                    self.wolno(t.neck_ring, self.top - 0.010 * k, self.top + 0.020 * k, 0.0030, 0.0050, 0, T.TAU, SHIRT, F_PLAIN, nu=33, nv=6, roll=0.003, back=0.005 * k, lod=((1, 1), (1, 2), (2, 4)))
                    return
                yp = self.vo[0] if op else t.yneck - 0.008 * k
                d = 0.0 if u == 0 else -0.0006
                t.patch(sf, [(-0.0045, yp), (-0.0045, self.ypas - 0.006 * k)], [(0.0045, yp), (0.0045, self.ypas - 0.006 * k)], 0.0014 + d, SHIRT, F_FINE, nu=4, nv=30, edge=0.0008, lod=(1, 1, 0), sh=0.96)
                for i in range(6):
                    y = t.yneck - 0.024 * k - i * 0.030 * k
                    if y < yp - 0.004:
                        t.button(sf, 0, y, 0.0024, WHITE, off=0.0028 if y > (0, self.ykam, self.yv)[u] + 0.012 * k else 0.0010)
                if op:
                    T.placket(t, sf, self.vo)
                kw = dict(op=0.65, edge=(sf, self.vo)) if op else {}
                if nad and u == 2:  # duży kołnierz wyłożony na klapy marynarki
                    t.linen = (*self.ctx['mar']['cloth'], self.ctx['mar']['linen'][2])
                if nad:
                    kw.update(fab=F_PLAIN, op=0.80, th=0.0060, tip=(0.0470, -0.0330))
                elif u == 0:
                    kw.update(on=t.linen[:2], oh=0.0044)
                elif u == 1:
                    kw.update(on=self.ctx['kam']['cloth'])
                self.wolno(T.shirt_collar, t, **kw)
                self.wez((nazwa, u))
                if sleeves == 'long':  # mankiet, nad którym zbiera się materiał
                    wy = p[HAND_L][1]
                    for s in (0, 1):
                        t.cuff(s, wy + 0.018, wy - 0.002, 0.0056 if u < 2 else 0.0048, SHIRT, F_FINE, lod=((1, 1), (1, 2), None))
                else:
                    ye = p[FORE_L][1] - 0.030 * k
                    for s in (0, 1):
                        t.cuff(s, ye + 0.010, ye - 0.004, 0.0100 if u < 2 else 0.0040, SHIRT, F_FINE)
            return f
        return self.szyj(nazwa, *(uszyj(u) for u in (0, 1, 2)))

    # ---- na szyi
    def krawat(self):
        """cały krawat: węzeł w kołnierzyku, szeroki koniec aż do paska"""
        t, k = self.t, self.k

        def f(u):
            def g():
                sf = self.wez(('kosz', u))
                T.tie(t, sf, self.top - 0.002, self.ypasa + 0.004 * k, spod=(None, self.ykam, self.yv)[u])
            return g
        self.szyj('krawat', f(0), f(1), f(2))

    def muszka(self):
        t, k = self.t, self.k

        def f(u):
            def g():
                sf = self.wez(('kosz', u))
                self.wolno(T.bowtie, t, sf, self.top - 0.012 * k)
            return g
        self.szyj('muszka', f(0), f(1), f(2))

    def chustka(self):
        t, k = self.t, self.k
        top = t.yneck + 0.004 * k

        def g():
            sf = self.wez(('koszr', 0))
            t.neck_ring(top + 0.012 * k, top - 0.006 * k, 0.0050, 0.0105, 0, T.TAU, TIE, F_FINE, nu=33, nv=5, roll=0.004, back=0.005 * k, points=0.0)
            t.patch(sf, [(-0.0060, top - 0.002), (-0.0150, top - 0.026 * k), (-0.0040, top - 0.044 * k)], [(0.0060, top - 0.002), (0.0110, top - 0.022 * k), (-0.0010, top - 0.044 * k)], 0.0060, TIE, F_FINE, nu=5, edge=0.0014, lod=(1, 1, 0), curl=0.002)
        self.szyj('chustka', g)

    def szalik(self):
        t, k = self.t, self.k

        def g():
            self.wez(('kosz', 2))
            t.neck_ring(self.top + 0.016 * k, self.top - 0.010 * k, 0.0060, 0.0130, 0, T.TAU, TIE, F_PLAIN, nu=33, nv=6, roll=0.006, back=0.004 * k)
        self.szyj('szalik', g)

    # ---- dół
    def dol(self):
        t, k = self.t, self.k
        self.szyj('buty', t.shoes)
        self.szyj('getry', lambda: T.spats(t))
        c = self.szyj('spodnie', t.trousers).st[0]
        t.pod = c.P, c.F[0]  # na tym leżą poły marynarek

    def pas(self):
        t, k = self.t, self.k

        def g(z=1.0):
            sf = self.wez(('koszr', 2))
            T.belt(t, sf, self.ypas, off=0.0050 - 0.0022 * z)
            for q in (0.30, 0.95, 1.0):  # szlufki
                a = T.sf_len(t, self.ypas) * q
                for sg in ((1, -1) if q < 1 else (1,)):
                    t.patch(sf, [(sg * a - 0.0032, self.ypas + 0.0125 * k), (sg * a - 0.0032, self.ypas - 0.0125 * k)], [(sg * a + 0.0032, self.ypas + 0.0125 * k), (sg * a + 0.0032, self.ypas - 0.0125 * k)], 0.0064 - 0.0030 * z, PANTS, F_MAIN, nu=3, nv=3, edge=0.0008, lod=(1, 0, 0))
        self.szyj('pas', lambda: g(0.0), g, g)

    def szelki(self):
        t, k = self.t, self.k

        def f(u):
            def g():
                sf = self.wez(('koszr', u))
                for sg in (1, -1):
                    T.strap(t, T.over(t, sg, 0.043, self.ypasa - 0.004 * k, 0.047, 0.016, self.ypasa - 0.004 * k, k), 0.0050 * k, 0.0024 if not u else 0.0014, TOP2, F_PLAIN)
            return g
        self.szyj('szelki', f(0), f(1), f(2))

    def ogrodniczki(self):
        def g():
            self.wez(('koszr', 0))
            T.bib(self.t, self.t.linen[2], self.t.ytal - 0.015 * self.k)
        self.szyj('ogr', g)

    # ---- kamizelka
    def kamizelka(self):
        t, k = self.t, self.k
        yw, yb = t.ytal, self.ykam
        hak = lambda g: (setattr(g, 'Pp', g.P.copy()), 0.0)[1]
        g = T.upper(t, TOP2, F_MAIN, yw - 0.062 * k, 0.0052, 0.0050, hull=lambda y: 0.0062 + 0.003 * smooth(yw, yw - 0.04, y), lv=1.0, lu=1.0, anc=(60, 60, 30), neck=(0.002, 0.009), seed=self.seed, bend=3e-9, time=0.35, end=0.05, w0=hak)
        g.extra = (*g.extra, 'Pp')
        t.cloth = t.linen[:2]
        self.zapisz('kam')
        g.cut(np.where(g.P[:, 1] > t.ysh - 0.10 * k, self.otwor(g.P) - 1, 1)).island()
        a = np.abs(g.arc(g.P))
        front = g.P[:, 2] > np.interp(g.P[:, 1], g.ys[::-1], g.cz[::-1])
        g.cut(g.P[:, 1] - yw - k * np.where(front, np.interp(a, [0, 0.022 * k, 0.062 * k], [-0.038, -0.054, -0.030]), -0.030))  # dwa szpice z przodu
        cut_v(t, g, (yb, t.yneck + 0.002 * k, 0.036 * k))
        T.neck_clear(t, g)
        full, memo = self.ctx['kam']['linen'], {}
        q = copy.copy(g); q.P = self.plaska(g, 0.0040, 0.0044, t.yhip - 0.010 * k)
        sfp = q.chart(yw - 0.055 * k, t.yneck - 0.002 * k)
        self.zapisz('kam2')

        def f(u):
            def h():
                self.wez('kam2' if u else 'kam')
                sf, c = (sfp, q) if u else (full[2], g)
                c.emit(TOP2, F_MAIN, (4200, 800, 170), lip=0.0030 if not u else 0.0020, seam=False, memo=memo)
                z = 0.5 if u else 1.0
                for sg in (1, -1):
                    T.pocket(t, sf, sg * 0.045 * k, yw + 0.030 * k, 0.034 * k, 0.0075 * k, off=0.0026 * z, slot=TOP2, tilt=0.003)
                t.patch(sf, [(-0.002, yb + 0.001), (-0.002, yw - 0.022 * k)], [(0.0055, yb + 0.001), (0.0055, yw - 0.022 * k)], 0.0018 * z, TOP2, nu=4, nv=16, edge=0.0010, lod=(1, 1, 0))
                for i in range(5):
                    t.button(sf, 0.0018, yb - 0.008 * k - i * (yb - yw + 0.012 * k) / 4.6, 0.0033, off=0.0042 if not u else 0.0022)
            return h
        self.szyj('kam', f(0), f(1))

        def dewizka():
            sf = self.wez('kam')
            a = np.linspace(0, 1, 12)
            for sg in (1, -1):
                t.patch(sf, [(sg * (0.002 + 0.043 * k * x) - (0 if sg > 0 else 0.0), yw + 0.034 * k - 0.016 * k * np.sin(np.pi * x)) for x in a], [(sg * (0.002 + 0.043 * k * x), yw + 0.0315 * k - 0.016 * k * np.sin(np.pi * x)) for x in a], 0.0045, METAL, F_METAL, nu=2, edge=0, lod=(1, 0, 0))
        self.szyj('dewizka', dewizka)

        def fartuch():  # barman: długi czarny fartuch przewiązany w pasie, aż za kolana
            self.wez('kam')
            y0, y1 = t.ytal - 0.012 * k, t.b.piv[SHIN_L][1] - 0.085 * k
            t.torso(y0 - (y0 - y1) * np.linspace(0, 1, 30), lambda y: 0.0125 + 0.0020 * smooth(y0, t.yhip, y), BLACK, F_MAIN, cols=(-2.35, 2.35), flare=lambda y: 0.010 * smooth(t.yhip, y1, y), lod=((1, 1), (2, 2), (4, 3)))
            T.belt(t, full[2], y0 - 0.006 * k, 0.0085 * k, BLACK, False, 0.0092)
        self.szyj('fartuch', fartuch)

    # ---- marynarki i płaszcze
    def marynarki(self):
        t, k = self.t, self.k

        def mar(dbl, roz):
            def f():
                yb = self.yv if not roz else t.yhip + 0.030 * k
                sf, _ = T.jacket(t, t.yhip - 0.062 * k, seed=self.seed, buttons=(3 if dbl else 2) if not roz else 0, dbl=dbl, peak=dbl, yb=yb, roz=roz)
                self.zapisz('marr' if roz else 'mar2' if dbl else 'mar')
                for sg in (1, -1):
                    T.pocket(t, sf, sg * 0.062 * k, t.yhip + 0.030 * k, 0.050 * k, 0.017 * k)
                T.pocket(t, sf, 0.064 * k, t.ysh - 0.060 * k, 0.034 * k, 0.0085 * k, off=0.0026, tilt=0.002)
            return f
        self.szyj('mar', mar(False, False))
        self.szyj('mar2', mar(True, False))
        self.szyj('marr', mar(False, True))
        for n, s in (('posz', SHIRT), ('poszk', TIE)):
            def f():
                sf = self.wez('mar')
                t.patch(sf, [(0.053 * k, t.ysh - 0.044 * k), (0.053 * k, t.ysh - 0.056 * k)], [(0.066 * k, t.ysh - 0.040 * k), (0.072 * k, t.ysh - 0.056 * k)], 0.0022, s, F_FINE, nu=4, edge=0.001, lod=(1, 0, 0))
            self.szyj(n, f)

    def plaszcze(self):
        t, k = self.t, self.k
        m = self.out['mar'].st[0]
        tul = m.F[0][~ramie(m, t.b.piv)[m.F[0]].any(1)]  # bez rękawów: poły płaszcza nie owijają rąk
        t.pod = np.r_[t.pod[0], m.P], np.r_[t.pod[1], tul + len(t.pod[0])]  # płaszcz leży też na marynarce
        kn, wy = t.b.piv[SHIN_L][1], t.b.piv[HAND_L][1]

        def plaszcz(pas):
            def f():
                sf, _ = T.jacket(t, kn - 0.045 * k, ease=0.0150, waist=-0.003, pad=0.010, slot=COAT, seed=self.seed, buttons=3, dbl=True, hem_cut=0, flare=0.007, lap=1.35, y_cuff=wy - 0.002)
                for sg in (1, -1):
                    T.pocket(t, sf, sg * 0.070 * k, t.yhip + 0.022 * k, 0.050 * k, 0.020 * k, off=0.0040, slot=COAT)
                if pas:
                    y = t.ytal + 0.006 * k
                    t._ly, t._ll = np.array([0, 2.0]), np.array([1, 1]) * abs(np.interp(y, t._jy, t._jl))
                    T.belt(t, sf, y, 0.011 * k, COAT, True, 0.0050, T.F_MAIN)
            return f
        self.szyj('plaszcz', plaszcz(False))
        self.szyj('plaszczp', plaszcz(True))

        def bosmanka():
            sf, _ = T.jacket(t, t.yhip - 0.075 * k, ease=0.0150, waist=0.0, pad=0.010, slot=COAT, seed=self.seed, buttons=4, dbl=True, hem_cut=0, flare=0.013, lap=1.35, yb=t.ysh - 0.045 * k, y_cuff=wy - 0.002)
            for sg in (1, -1):
                T.pocket(t, sf, sg * 0.062 * k, t.yhip + 0.020 * k, 0.010 * k, 0.040 * k, off=0.0032, slot=COAT)
        self.szyj('bosmanka', bosmanka)

    def szata(self):
        t, k = self.t, self.k

        def f():
            sf, _ = T.jacket(t, t.b.piv[SHIN_L][1] - 0.045 * k, ease=0.0150, waist=-0.003, pad=0.010, slot=COAT, seed=self.seed, buttons=3, dbl=True, hem_cut=0, flare=0.007, lap=1.35, y_cuff=t.b.piv[HAND_L][1] - 0.002, v=False)
            t.neck_ring(self.top - 0.004 * k, self.top + 0.016 * k, 0.0060, 0.0072, 0.10, T.TAU - 0.10, TOP2, F_MAIN, nu=33, nv=4, back=0.007 * k, dip=0.004 * k)
        self.szyj('szata', f)


def uszyj(b, skora):
    """cała szafa dla jednej budowy ciała; skora(Out, info) dokłada skórę widoczną przy najkrótszym rękawie i rozpiętej koszuli"""
    s = Szafa(b)
    t, k = s.t, s.k
    s.dol()
    s.marynarki(); s.plaszcze()
    if getattr(b, 'build', '') == 'm1':
        s.szata()
    s.kamizelka()
    d, r = s.plotno('kosz', 'long'), s.plotno('koszr', 'rolled')
    s.koszula('kosz', d, 'long'); s.koszula('koszo', d, 'long', op=True); s.koszula('koszn', d, 'long', op=True, nad=True)
    s.koszula('koszr', r, 'rolled'); s.koszula('koszro', r, 'rolled', op=True)
    s.koszula('golf', s.plotno('golf', 'long'), 'long')
    s.krawat(); s.muszka(); s.chustka(); s.szalik(); s.pas(); s.szelki(); s.ogrodniczki()
    s.szyj('skora', lambda: skora(t.o, dict(neck=t.yneck + 0.004 * k, hands=b.piv[FORE_L][1] - 0.012 * k, open=0.090 * k, sama=True)))
    dopasuj_wszystko(s.out, b.piv)
    return s.out


# ---------------------------------------------------------------- co kogo zasłania
def _kierunki(n=48):
    """stały zestaw kierunków półkuli ważony cosinusem (układ lokalny, z = normalna)"""
    i = np.arange(n) + 0.5
    r, a = np.sqrt(i / n), i * 2.399963
    return np.c_[r * np.cos(a), r * np.sin(a), np.sqrt(1 - i / n)]


KIER = _kierunki()


def ramie(o, piv):
    """punkty ręki: cień i zasłanianie między ręką a tułowiem nie zostają na stałe, bo ręka się rusza"""
    return np.isin(o.b1, (FORE_L, FORE_R, HAND_L, HAND_R)) | (o.b1 >= 40) | (np.isin(o.b1, (T.ARM_L, T.ARM_R)) & (o.P[:, 1] < piv[T.ARM_L][1] - 0.05))


def _jasno(P, N, mz, od):
    """jaka część nieba nad punktem jest odsłonięta"""
    u = np.cross(N, np.where(np.abs(N[:, :1]) < 0.8, [[1.0, 0, 0]], [[0, 1.0, 0]])); u /= np.maximum(np.linalg.norm(u, axis=1, keepdims=True), 1e-9)
    v = np.cross(N, u)
    D = (u[:, None] * KIER[None, :, :1] + v[:, None] * KIER[None, :, 1:2] + N[:, None] * KIER[None, :, 2:]).reshape(-1, 3)
    return 1 - mz.ray.intersects_any(np.repeat(P + N * od, len(KIER), 0), D).reshape(-1, len(KIER)).mean(1)


def para(w, z, wolne, piv, zapas=0.010, ark=None, rekaw=False):
    """spodnia w pod wierzchnią z (zbieracze): -> trójkąty do ukrycia na trzech poziomach, cień na punkt, o ile punkt wystaje"""
    n = len(w.P)
    hid, cien, wyst, jasno = np.zeros(n, bool), np.ones(n), np.zeros(n), np.ones(n)
    aw, az = ramie(w, piv), ramie(z, piv)[z.F[0]]
    blisko = np.isfinite(cKDTree(z.P).query(w.P, distance_upper_bound=0.06)[0])
    szew = np.unique(z.F[0][az.any(1) & ~az.all(1)])  # linia wszycia rękawa: kawałek z drugiej strony domyka otwór, inaczej pacha wyglądałaby na odsłoniętą
    przy = (cKDTree(z.P[szew]).query(z.P)[0] < 0.050)[z.F[0]].all(1) if len(szew) else np.zeros(len(z.F[0]), bool)
    for reka in (False, True):
        i = np.flatnonzero(blisko & (aw == reka))
        f = z.F[0][(az.any(1) if reka else ~az.all(1)) | przy]
        if not len(i) or not len(f):
            continue
        mz = trimesh.Trimesh(z.P, f, process=False)
        P, N = w.P[i], w.N[i]
        # punkt ponad wierzchnią albo tuż pod nią: liczony tak, jakby leżał pod spodem, chyba że ma być na wierzchu
        o = P + N * 0.012
        loc, ray, tri = mz.ray.intersects_location(o, -N, multiple_hits=True)
        h = 0.012 - np.linalg.norm(loc - o[ray], axis=1)  # wysokość wierzchniej nad punktem
        ok = (h > -0.010) & (h < 0.0012) & ((mz.face_normals[tri] * N[ray]).sum(1) > 0.5)
        low = np.zeros(len(i)); np.minimum.at(low, ray[ok], h[ok] - 0.0012)
        low[wolne[i]] = 0
        wyst[i] = np.maximum(-low - 0.0012, 0)
        S = P + N * low[:, None]
        jasno[i] = _jasno(S, N, mz, 0.0004)
        c = _jasno(np.where(wolne[i][:, None], P, S), N, mz, 0.0055)
        cien[i] = np.clip(0.30 + 0.70 * c ** 0.9 * 1.12, 0.25, 1.0)
    f = w.F[0]  # gładkie przejście cienia: bez ząbków na trójkątach
    i, j = np.r_[f[:, 0], f[:, 1], f[:, 2], f[:, 1], f[:, 2], f[:, 0]], np.r_[f[:, 1], f[:, 2], f[:, 0], f[:, 0], f[:, 1], f[:, 2]]
    d = np.maximum(np.bincount(i, minlength=n), 1)
    for _ in range(4):
        cien = cien * 0.4 + 0.6 * np.where(np.bincount(i, minlength=n) > 0, np.bincount(i, cien[j], n) / d, cien)
    if ark and ark < n:  # guzik, plisa i kieszeń znikają razem z materiałem, na którym są naszyte
        k = np.arange(ark, n)[~wolne[ark:]]
        jasno[k] = np.minimum(jasno[k], jasno[cKDTree(w.P[:ark]).query(w.P[k])[1]])
    if len(szew) and np.isin(z.b1, (FORE_L, FORE_R)).any():  # wierzchnia z rękawami: pod pachą zasłania zawsze: fałda zgiętego rękawa potrafi tu przeciąć obie warstwy
        jasno[(cKDTree(z.P[szew]).query(w.P)[0] < 0.045) & ~wolne] = 0
    if rekaw:  # rękaw schowany w całości w dłuższym rękawie wierzchniej
        jasno[aw] = 0
    widac = jasno > 0.045
    q = np.flatnonzero(widac)
    if len(q):
        b = np.flatnonzero(~widac)
        r = np.where(w.P[b, 1] < z.P[:, 1].min() + 0.05, 0.030, zapas) if len(b) else np.zeros(0)  # przy dole wierzchniej więcej: w ruchu się unosi
        if ark and ark < n:
            r[(b >= ark) & ~wolne[b]] = 0.0035
        hid[b] = cKDTree(w.P[q]).query(w.P[b])[0] > r
    else:
        hid[:] = True
    T0, F = cKDTree(w.P), []
    for l, f in enumerate(w.F):
        if not len(f):
            F.append(np.zeros(0, bool)); continue
        x = hid[f].all(1)
        if l and x.any():  # duży trójkąt może mieć rogi pod spodem, a środek w wycięciu
            A = w.P[f[x]]
            s = np.concatenate([A.mean(1), (A[:, 0] + A[:, 1]) / 2, (A[:, 1] + A[:, 2]) / 2, (A[:, 2] + A[:, 0]) / 2])
            y = hid[T0.query(s)[1]].reshape(4, -1).all(0)
            x[np.flatnonzero(x)[~y]] = False
        F.append(x)
    return F, cien, wyst * ~hid


def przesun(o, ark, q, znak, r=0.018, sig=0.009):
    """przesuwa część wzdłuż gładkiej normalnej o q (na punkt arkusza): stożek wokół miejsca, potem wygładzenie; guziki, plisy i kieszenie jadą razem z materiałem pod nimi"""
    n = ark or len(o.P)
    P, N0 = o.P[:n], o.N[:n]
    nb = cKDTree(P).query_ball_point(P, r)
    i = np.repeat(np.arange(n), [len(x) for x in nb]); j = np.concatenate([np.asarray(x, int) for x in nb])
    d = np.linalg.norm(P[i] - P[j], axis=1)
    ok = (N0[i] * N0[j]).sum(1) > 0.2
    i, j, d = i[ok], j[ok], d[ok]
    sr = lambda v, w: np.stack([np.bincount(i, v[j, c] * w, n) for c in range(v.shape[1])], 1) / np.maximum(np.bincount(i, w, n), 1e-9)[:, None]
    N = sr(N0, np.exp(-(d / sig) ** 2)); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    e = np.zeros(n); np.maximum.at(e, i, q[j] * np.clip(1.25 * (1 - d / r), 0, 1))
    e = np.maximum(sr(e[:, None], np.exp(-(d / 0.007) ** 2))[:, 0], q)
    D = N * e[:, None] * znak
    if n < len(o.P):  # naszywki sztywno: przesunięcie z najbliższych punktów arkusza
        w, k = cKDTree(P).query(o.P[n:], 6)
        g = np.exp(-(w / 0.006) ** 2) + 1e-9
        D = np.r_[D, (D[k] * g[..., None]).sum(1) / g.sum(1, keepdims=True)]
    return D


def wcisnij(c, u, nad, piv, luz=0.0010, dno=0.010, ile=0.012):
    """część c w układzie u układa się pod wierzchnimi nad: gdzie byłaby nad którąś albo tuż pod nią, materiał się cofa. Kołnierz (wolne) zostaje na wierzchu"""
    o = c.at(u)
    n = c.ark or len(o.P)
    q, aw = np.zeros(n), ramie(o, piv)[:n]
    for z in nad:
        az = ramie(z, piv)[z.F[0]]
        blisko = np.isfinite(cKDTree(z.P).query(o.P[:n], distance_upper_bound=0.05)[0])
        for reka in (False, True):
            f = z.F[0][az.any(1) if reka else ~az.all(1)]
            k = np.flatnonzero((aw == reka) & blisko)
            if not len(f) or not len(k):
                continue
            m = trimesh.Trimesh(z.P, f, process=False)
            loc, ray, tri = m.ray.intersects_location(o.P[k] + o.N[k] * ile, -o.N[k], multiple_hits=True)
            h = ile - np.linalg.norm(loc - (o.P[k] + o.N[k] * ile)[ray], axis=1)
            g = (h > -dno) & (h < luz) & ((m.face_normals[tri] * o.N[k[ray]]).sum(1) > 0.5)
            np.maximum.at(q, k[ray[g]], luz - h[g])
    q[c.wolne[:n]] = 0
    if not q.any():
        return 0.0
    D = przesun(o, c.ark, q, -1)
    o.P = o.P + D * ~c.wolne[:, None]
    return q.max()


def unies(c, u, pod, piv, luz=0.0006, ile=0.012, tasma=0, szer=0):
    """cienka część leżąca na wierzchu (pasek, szelki, krawat, karczek) kładzie się na tym, co pod nią. tasma: tyle punktów ma szerokość taśmy, która przesuwa się wtedy cała naraz (nie rozpycha się na boki)"""
    o = c.at(u)
    n = len(o.P)
    q, ao = np.zeros(n), ramie(o, piv)
    for w, wolne in pod:
        f = w.F[0][~ramie(w, piv)[w.F[0]].all(1) & ~wolne[w.F[0]].any(1)]
        m = trimesh.Trimesh(w.P, f, process=False)
        loc, ray, tri = m.ray.intersects_location(o.P + o.N * ile, -o.N, multiple_hits=False)
        h = ile - np.linalg.norm(loc - (o.P + o.N * ile)[ray], axis=1)
        g = (m.face_normals[tri] * o.N[ray]).sum(1) > 0.3
        np.maximum.at(q, ray[g], h[g] + luz)
    q = np.minimum(np.maximum(q, 0), 0.006)
    if q.any() and tasma:
        assert n % (2 * tasma) == 0, n
        e, N = q.reshape(2, -1, tasma).max(2), o.N.reshape(2, -1, tasma, 3)[:, :, tasma // 2]
        N = gaussian_filter1d(N, 1.5, axis=1, mode='nearest'); N /= np.linalg.norm(N, axis=2, keepdims=True)
        e = np.maximum(gaussian_filter1d(maximum_filter1d(e, 3, axis=1), 1.5, axis=1, mode='nearest'), e)
        o.P = o.P + np.repeat((N * e[..., None])[:, :, None], tasma, 2).reshape(-1, 3)
    elif q.any():
        o.P = o.P + przesun(o, None, q, 1, *((szer, szer) if szer else ()))  # szer: kierunek wspólny dla całej szerokości
    return q.max()


def dopasuj_wszystko(cz, piv):
    """po tym w spoczynku żadna warstwa nie wychodzi spod następnej, w żadnym zestawie: od wierzchu w głąb spodnie części układają się pod wierzchnimi"""
    kos = [n for n in ('kosz', 'koszo', 'koszn', 'koszr', 'koszro', 'golf') if n in cz]
    a = lambda n, u=0: cz[n].at(u)
    sp = [(a('spodnie'), cz['spodnie'].wolne)]
    ple = [a(n) for n in ('plaszcz', 'bosmanka', 'szata') if n in cz]
    for n in ('mar', 'mar2', 'marr'):  # marynarka ma drugi układ: pod płaszczem
        cz[n].st = [cz[n].st[0], copy.copy(cz[n].st[0])]
        wcisnij(cz[n], 2, ple, piv, 0.0048, dno=0.016, ile=0.016)
    mar = [a(n) for n in ('mar', 'mar2', 'marr')]
    wierzch = mar + ple
    wcisnij(cz['kam'], 2, wierzch, piv, 0.0026)  # luz na skręt tułowia
    wcisnij(cz['spodnie'], 0, mar[:2] + ple, piv, 0.0024)  # zostaje miejsce na pasek
    for u in range(3):
        unies(cz['pas'], u, sp, piv)
        unies(cz['krawat'], u, [(a('kosz', u), cz['kosz'].wolne)], piv, 0.0003, szer=0.030)
        ks = [(a(n, u), cz[n].wolne) for n in kos]
        unies(cz['szelki'], u, ks + sp, piv, 0.0004, tasma=5)
        for n in ('chustka', 'szalik', 'muszka'):
            unies(cz[n], u, [(a(m, u), cz[m].wolne) for m in ('kosz', 'koszr') if m in cz], piv, 0.0004)
    unies(cz['ogr'], 0, [(a(n, 1), cz[n].wolne) for n in kos] + sp, piv)
    unies(cz['fartuch'], 0, [(a('kam'), cz['kam'].wolne)] + sp, piv)
    for u, nad in ((1, [a('kam')]), (2, wierzch + [a('kam', 2)])):
        for n in ('pas', 'krawat', 'szelki'):
            wcisnij(cz[n], u, nad, piv, 0.0006)
        for n in kos:
            wcisnij(cz[n], u, nad, piv, 0.0018); wcisnij(cz[n], u, [a('krawat', u), a('spodnie')], piv, 0.0008)
    for u in (1, 2):
        unies(cz['pas'], u, sp, piv, 0.0002)
    for n in kos:
        wcisnij(cz[n], 0, [a('spodnie'), a('krawat')], piv, 0.0008)


def zaslania(w, z):
    """czy dla tej pary w ogóle jest co liczyć"""
    (mw, kw, _), (mz, kz, _) = CZESCI[w], CZESCI[z]
    if kw >= kz or (mw == mz and mw != DODATEK) or z in ('dewizka', 'posz', 'poszk', 'muszka'):
        return False
    if w == 'skora':
        return mz == KOSZULA
    if w in ('buty', 'getry'):
        return z in ('spodnie', 'getry')
    if z == 'szelki':
        return mw == KOSZULA
    return z != 'pas' or w == 'spodnie'


# ---------------------------------------------------------------- składanie (to samo robi gra: kx_wear)
def rozbierz(zestaw):
    """'kosz+krawat+mar' -> części po kolei od ciała"""
    return sorted({'skora', 'buty', 'spodnie', *zestaw.split('+')}, key=lambda n: CZESCI[n][1])


def uklady(cz):
    return {n: max([uklad(n, m) for m in cz if CZESCI[m][1] > CZESCI[n][1]] + [0]) for n in cz}


def zloz(szafa, zestaw):
    """cały strój jako jeden zbieracz (do cienia na szyi i podglądu)"""
    czesci, pary = szafa
    cz = rozbierz(zestaw); u = uklady(cz)
    o = Out(); A = ('P', 'N', 'uv', 'slot', 'fab', 'sh', 'b1', 'b2', 'w2', 'ed', 'b3', 'b4', 'w3', 'w4')
    n0 = 0
    for n in cz:
        c = czesci[n].at(u[n])
        zas = [pary[n, m] for m in cz if (n, m) in pary]
        for a in A:
            getattr(o, a).append(getattr(c, a))
        o.sh[-1] = czesci[n].st[0].sh * np.prod([p[1] for p in zas] + [np.ones(len(c.P))], 0)
        for l in range(3):
            h = np.zeros(len(c.F[l]), bool)
            for p in zas:
                h |= p[0][l]
            o.F[l].append(c.F[l][~h] + n0)
        n0 += len(c.P)
    return o.done()


def warstwy(nazwa, c, piv):
    """kolejność w głębi obrazu na punkt (patrz VERT_LAYER w silniku)"""
    o = c.st[0]
    l = np.full(len(o.P), float(CZESCI[nazwa][2]))
    if CZESCI[nazwa][0] != SKORA:
        l += np.isin(o.slot, (BLACK, METAL, WHITE)) * 1.0
    if nazwa in ('buty', 'getry'):
        l = np.maximum(CZESCI[nazwa][2], 12 * (1 - T.smooth(0.010, 0.030, o.P[:, 1])))  # podeszwa stoi na ziemi
    if CZESCI[nazwa][0] == KOSZULA:
        l[c.wolne] = 11 if nazwa == 'koszn' else 9
    if nazwa == 'skora':
        reka = np.isin(o.b1, (HAND_L, HAND_R)) | (o.b1 >= 40)
        l = np.where(reka, 12 * T.smooth(0.004, 0.020, piv[HAND_L][1] - o.P[:, 1]), 0)  # dłoń leży na ubraniu, ale nadgarstek chowa się w rękawie
    return np.clip(l, 0, 13)
