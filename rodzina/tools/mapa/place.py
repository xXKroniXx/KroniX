# Puste działki: generator sam znajduje wolne prostokąty między domami i daje im zajęcie zgodne z dzielnicą (zagrody, składy, bocznice,
# ogródki, boiska, rumowiska). Gra stawia na nich obiekty w src/place.c; kolejność nazw = numer rodzaju w tamtym pliku (PL_*).
import math, random
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
import dzielnice as dz
import miejsca

RODZAJE = 'ZAGRODY BOCZNICA DRZEWO WEGIEL ZLOM OGRODKI BOISKO PRANIE RUINA UGOR CIEZAROWKI SKLAD BUDY PLACZABAW GARAZE SKWER BUDOWA KORT SAD RONDO MUSZLA PERGOLA OGROD POMOST MPLAC MPASAZ TARG NABRZEZE LODZIE LUNAPARK TARAS CYPEL CMENTARZ PLOT GOLF PLAZA WARSZTAT'.split()
PL = {n: i for i, n in enumerate(RODZAJE)}
#            rodzaj: (najmniejsza szerokość, głębokość, największa szerokość, głębokość, podłoże: znak kafla)
WYM = {'ZAGRODY': (14, 12, 48, 40, 'l'), 'BOCZNICA': (30, 9, 64, 30, '/'), 'DRZEWO': (12, 9, 30, 26, 'l'), 'WEGIEL': (11, 9, 26, 24, 'l'), 'ZLOM': (10, 8, 28, 26, 'l'),
       'OGRODKI': (8, 7, 26, 24, '"'), 'BOISKO': (19, 19, 34, 32, '"'), 'PRANIE': (6, 6, 16, 14, 'l'), 'RUINA': (7, 8, 14, 18, 'l'), 'UGOR': (6, 6, 40, 40, ';'),
       'CIEZAROWKI': (14, 11, 32, 26, 'c'), 'SKLAD': (8, 7, 34, 30, 'l'), 'BUDY': (10, 9, 34, 30, 'l'), 'PLACZABAW': (9, 9, 15, 13, 'l'), 'GARAZE': (9, 6, 26, 9, 'l'),
       'SKWER': (9, 9, 34, 30, '"'), 'BUDOWA': (12, 12, 24, 22, 'l'), 'KORT': (11, 19, 26, 26, '"'), 'SAD': (9, 9, 30, 28, '"'),
       'RONDO': (9, 9, 19, 19, '/'), 'MUSZLA': (15, 13, 20, 17, '/'), 'PERGOLA': (9, 5, 16, 5, '/'), 'OGROD': (17, 13, 22, 24, '"'), 'POMOST': (9, 9, 9, 9, '"'),  # od RONDA tylko w parkach (parki.py)
       'MPLAC': (20, 40, 24, 48, '='), 'MPASAZ': (14, 5, 40, 10, '='), 'TARG': (16, 9, 60, 40, ':'), 'NABRZEZE': (12, 5, 40, 14, ':'), 'LODZIE': (9, 9, 14, 12, '='), 'LUNAPARK': (56, 32, 56, 32, '='), 'TARAS': (9, 5, 24, 24, '='), 'CYPEL': (18, 32, 18, 32, '='), 'CMENTARZ': (12, 8, 40, 40, None), 'WARSZTAT': (10, 12, 20, 30, 'l'), 'PLOT': (4, 1, 200, 2, None), 'GOLF': (8, 8, 40, 90, None), 'PLAZA': (20, 8, 60, 16, None)}  # molo.c: stawiane ręcznie (miejsca.PLAC_WPROST)
BIEDNE = [(3, 'UGOR'), (3, 'PRANIE'), (2, 'RUINA'), (2, 'BOISKO'), (2, 'PLACZABAW'), (2, 'OGRODKI'), (2, 'GARAZE'), (1, 'SKLAD')]
ZWYKLE = [(3, 'OGRODKI'), (2, 'BOISKO'), (2, 'PLACZABAW'), (2, 'SAD'), (2, 'GARAZE'), (1, 'UGOR'), (1, 'SKWER'), (1, 'PRANIE')]
MIX = {'loop': [(3, 'SKWER'), (2, 'BUDOWA'), (1, 'CIEZAROWKI')], 'obrzeze': [(3, 'SKWER'), (2, 'BUDOWA'), (2, 'CIEZAROWKI'), (1, 'UGOR')], 'rivernorth': [(3, 'CIEZAROWKI'), (3, 'SKLAD'), (2, 'DRZEWO'), (1, 'BUDOWA'), (1, 'UGOR')],
       'levee': [(3, 'UGOR'), (2, 'RUINA'), (2, 'SKLAD'), (2, 'PRANIE'), (1, 'ZLOM')], 'chinatown': [(3, 'PRANIE'), (2, 'OGRODKI'), (2, 'SKLAD'), (1, 'PLACZABAW')], 'motory': [(4, 'CIEZAROWKI'), (2, 'ZLOM'), (2, 'SKLAD'), (1, 'UGOR')],
       'italia': BIEDNE, 'polonia': BIEDNE, 'barakowa': [(3, 'BUDY')] + BIEDNE, 'zachod': ZWYKLE, 'zachodb': BIEDNE + ZWYKLE, 'poludnie': BIEDNE + ZWYKLE, 'oldtown': ZWYKLE, 'miasteczko': [(3, 'SAD'), (2, 'OGRODKI'), (1, 'BOISKO')],
       'gold': [(3, 'SKWER'), (2, 'KORT')], 'kenwood': [(3, 'SKWER'), (3, 'KORT'), (2, 'SAD')], 'beverly': [(3, 'SAD'), (1, 'KORT')], 'rynek': [(1, 'SKWER')],
       'fabryki': [(4, 'SKLAD'), (3, 'DRZEWO'), (3, 'WEGIEL'), (3, 'BOCZNICA'), (2, 'ZLOM'), (2, 'CIEZAROWKI'), (2, 'UGOR')], 'huta': [(4, 'WEGIEL'), (4, 'SKLAD'), (3, 'BOCZNICA'), (2, 'ZLOM')],
       'rzeznie': [(9, 'ZAGRODY'), (2, 'BOCZNICA'), (1, 'CIEZAROWKI'), (1, 'SKLAD')]}
DOMY = {dz.ST[n] for n in ('TENEMENT', 'TWOFLAT', 'BUNGALOW', 'HOUSE', 'ROWHOUSE', 'MANSION', 'VILLA', 'COTTAGE', 'COURT')}
BEZ = [(2236, 1000, 2456, 1076), (1560, 0, 2320, 250), (1290, 210, 1530, 480), (2066, 256, 2198, 556), (1078, 748, 1182, 892), (968, 1303, 1064, 1482), (2152, 1170, 2214, 1700), (2206, 1100, 2300, 1700), (2136, 2138, 2270, 2370), (2226, 1700, 2300, 2130),
       (566, 1966, 956, 2376), (1950 - 62, 2426 - 34, 1950 + 62, 2426 + 34)]  # parki, plaże, lotnisko, wesołe miasteczko


def znajdz(D, W, H, log=print):
    """dopisuje D.plac = [dict(x, z, w, d, n, k, h)] i zajmuje raster (-7000 - i)"""
    los = random.Random(1212)
    wol = (D.id.reshape(H, 2, W, 2) == 0).all((1, 3)) & (D.wk > 1.5) & (D.sd < -4.0)
    ok = np.isin(D.typ, [t for t in MIX])
    wol &= ok
    im = Image.new('L', (W, H), 0)
    dr = ImageDraw.Draw(im)
    for x0, z0, x1, z1 in BEZ:
        dr.rectangle((x0, z0, x1, z1), fill=1)
    for b in D.b:  # podwórka zostają przy domach
        n, w, d = b['n'], b['w'], b['d']
        u = np.array([-n[1], n[0]])
        t = 7.0 if b['st'] in DOMY else 1.2
        c = np.array([b['x'], b['z']])
        P = [c + u * s * (w / 2 + 1.0) + n * q for s, q in ((-1, d / 2 + 0.8), (1, d / 2 + 0.8), (1, -d / 2 - t), (-1, -d / 2 - t))]
        dr.polygon([(float(p[0]) - 0.5, float(p[1]) - 0.5) for p in P], fill=1)
    wol &= np.array(im) == 0
    I = D.id[::2, ::2]
    _, (dz_, dx_) = nd.distance_transform_edt(I <= 0, return_indices=True)  # najbliższy dom daje kierunek, najbliższa ulica zwrot
    dom = I[dz_, dx_]
    _, (uz_, ux_) = nd.distance_transform_edt(D.wk > 0, return_indices=True)
    D.id[D.id == -6500] = 0  # miejsce trzymane dla działek ustawionych ręcznie (buduj.py)
    D.plac = []
    for k, x, z, w, d, fr, r, kafel in miejsca.PLAC_WPROST:
        n = np.array({'N': (0, -1), 'S': (0, 1), 'W': (-1, 0), 'E': (1, 0)}[fr], float)
        px, pz = D.siatka(x, z, w, d, n, 0.0)
        kol = int((D.id[(pz * D.K).astype(int), (px * D.K).astype(int)] > 0).sum())
        if kol > 60:
            log('UWAGA działka %s (%d, %d) wchodzi na domy (%d)' % (k, x, z, kol))
        D.plac.append(dict(x=float(x), z=float(z), w=float(w), d=float(d), n=n, k=k, h=(int(x * 7) * 31 + int(z * 5)) % 65536, r=r, kafel=kafel))
        D.zajmij(x, z, w, d, n, -7000 - len(D.plac))
    ost = []

    def sprawdz(c, u, n, a0, a1, b0, b1):
        A = np.arange(a0, a1 + 0.01, 0.9)
        B = np.arange(b0, b1 + 0.01, 0.9)
        x = (c[0] + u[0] * A[:, None] + n[0] * B[None, :]).astype(int)
        z = (c[1] + u[1] * A[:, None] + n[1] * B[None, :]).astype(int)
        if x.min() < 4 or z.min() < 4 or x.max() > W - 5 or z.max() > H - 5:
            return False
        return bool(wol[z, x].all())

    for prog in (14, 14, 11, 9, 7, 6, 5, 4.2, 3.1):
        dt = nd.distance_transform_edt(wol)
        mx = (dt == nd.maximum_filter(dt, size=7)) & (dt >= prog)
        zz, xx = np.nonzero(mx)
        kol = np.argsort(-dt[zz, xx], kind='stable')
        for q in kol:
            x, z = int(xx[q]), int(zz[q])
            if not wol[z, x]:
                continue
            g = np.array([ux_[z, x] - x, uz_[z, x] - z], float)
            m = D.b[dom[z, x] - 1]['n']
            n = max((m, -m, np.array([-m[1], m[0]]), np.array([m[1], -m[0]])), key=lambda e: float(e @ g))
            for kat in (0, 90, 180, 270):  # ulice zwykle idą równo z siatką: wtedy i działka
                e = np.array([math.sin(math.radians(kat)), math.cos(math.radians(kat))])
                if n @ e > math.cos(math.radians(8)):
                    n = e
            u = np.array([-n[1], n[0]])
            c = np.array([x + 0.5, z + 0.5])
            r = min(dt[z, x] * 0.62, 9.0)
            while r > 2.4 and not sprawdz(c, u, n, -r, r, -r, r):
                r -= 0.8
            if r <= 2.4:
                continue
            L = [-r, r, -r, r]
            zyw = [1, 1, 1, 1]
            while any(zyw):
                for i in range(4):
                    if not zyw[i]:
                        continue
                    M = list(L)
                    M[i] += 1.0 if i & 1 else -1.0
                    if M[1] - M[0] > 62 or M[3] - M[2] > 44:
                        zyw[i] = 0
                        continue
                    pas = (M[i], M[i], L[2], L[3]) if i < 2 else (L[0], L[1], M[i], M[i])
                    if sprawdz(c, u, n, *pas):
                        L = M
                    else:
                        zyw[i] = 0
            w, d = L[1] - L[0], L[3] - L[2]
            typ = D.typ[z, x]
            blisko = [k for k, px, pz in ost[-400:] if math.hypot(px - x, pz - z) < 70]
            kand = [(v * (0.25 if blisko.count(k) else 1.0) if k not in ('ZAGRODY', 'SKLAD') else v, k) for v, k in MIX[typ] if w >= WYM[k][0] and d >= WYM[k][1] and (k != 'GARAZE' or d < 14) and (k not in ('UGOR',) or w * d < 700)]
            if not kand:
                if min(w, d) < 5:
                    continue
                kand = [(1, 'UGOR' if typ not in ('gold', 'kenwood', 'loop', 'rynek') else 'SKWER')]
            k = los.choices([t[1] for t in kand], [t[0] for t in kand])[0]
            mw, md = WYM[k][2], WYM[k][3]
            if w > mw:  # reszta zostaje dla sąsiedniej działki
                s = los.choice((0, 1))
                L[1 - s if s else 1] = L[0] + mw if not s else L[1]
                if s:
                    L[0], L[1] = L[1] - mw, L[1]
                w = mw
            if d > md:
                L[2] = L[3] - md
                d = md
            c = c + u * (L[0] + L[1]) / 2 + n * (L[2] + L[3]) / 2
            P = [c + u * a * (w / 2 + 0.9) + n * b * (d / 2 + 0.9) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            x0, x1, z0, z1 = int(min(p[0] for p in P)) - 1, int(max(p[0] for p in P)) + 2, int(min(p[1] for p in P)) - 1, int(max(p[1] for p in P)) + 2
            m = Image.new('L', (x1 - x0, z1 - z0), 0)
            ImageDraw.Draw(m).polygon([(float(p[0]) - x0 - 0.5, float(p[1]) - z0 - 0.5) for p in P], fill=1)
            wol[z0:z1, x0:x1] &= np.array(m) == 0
            ost.append((k, x, z))
            f = [c + n * (d / 2 + 2.6) + u * a * w / 2 for a in (-0.6, 0, 0.6)]
            ul = all(D.wk[int(q_[1]), int(q_[0])] < 1.6 for q_ in f)  # front przy samym chodniku
            D.plac.append(dict(x=float(c[0]), z=float(c[1]), w=float(w), d=float(d), n=n, k=k, h=los.randrange(65536), r=int(ul)))
            D.zajmij(c[0], c[1], w, d, n, -7000 - len(D.plac))
    import collections
    log('puste działki: %d zagospodarowanych' % len(D.plac), dict(collections.Counter(p['k'] for p in D.plac)), 'wolne jeszcze %.2f km2' % (wol.sum() * 1.9 * 1.9 / 1e6))
    return wol
