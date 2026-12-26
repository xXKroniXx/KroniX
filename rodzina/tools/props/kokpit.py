"""Szczegółowe kokpity (osobne siatki D_NAZWA): puszka zegarów, konsola z gałkami i stacyjką, schowek, zegar, radio, osłony, lusterko, listwy, pedały.
Gra rysuje je tylko z bliska (src/kokpit.c), tarcze zegarów i wskazówki dokłada sama. Układ zegarów (ZEGARY) musi się zgadzać z GAU w src/kokpit.c."""
import numpy as np

LAK, BLO, CHR, SZY, GUM, CIE, WNE, KOS, BAK, DRE, GIL, MOS, SZK, CZE, TAP, PAP = range(16)
# lakier nadwozia, czarna emalia, chrom, szkło, guma, cień, skóra, kość słoniowa, brązowy bakelit, orzech, giloszowana blacha, mosiądz, mleczne szkło, czerwień, sukno, papier
TILT = 0.30
ZEGARY = ((0.0, 0.001, 0.0300), (-0.0535, 0.0190, 0.0168), (-0.0535, -0.0172, 0.0168), (0.0535, 0.0190, 0.0168), (0.0535, -0.0172, 0.0168))  # z, y, promień: prędkość, paliwo, woda, olej, ładowanie
# deska: materiał pasa, konsoli i gałek, radio, uchwyt pasażera, dodatki
STYL = {'SEDAN': dict(pas=DRE, kon=BLO, gal=KOS, medal=1), 'COUPE': dict(pas=GIL, kon=CHR, gal=BLO, radio=1), 'ROADSTER': dict(pas=GIL, kon=CHR, gal=KOS, uchwyt=1), 'LIMO': dict(pas=DRE, kon=CHR, gal=KOS, radio=1, uchwyt=1),
        'TAXI': dict(pas=BLO, kon=BLO, gal=BAK, taks=1, medal=1), 'POLICE': dict(pas=BLO, kon=BLO, gal=BAK, odbiornik=1), 'VAN': dict(pas=LAK, kon=BLO, gal=BAK), 'PICKUP': dict(pas=LAK, kon=BLO, gal=BAK, medal=1),
        'TUDOR': dict(pas=LAK, kon=BLO, gal=BAK), 'KOMBI': dict(pas=DRE, kon=BLO, gal=KOS, medal=1), 'OPLYW': dict(pas=GIL, kon=CHR, gal=KOS, radio=1), 'SPEEDSTER': dict(pas=GIL, kon=CHR, gal=BLO, uchwyt=1), 'WYSCIG': dict(pas=GIL, kon=BLO, gal=BAK),
        'PHAETON': dict(pas=DRE, kon=CHR, gal=KOS, radio=1, uchwyt=1), 'KARAWAN': dict(pas=DRE, kon=BLO, gal=BAK, medal=1)}
CIEZKI = dict(pas=LAK, kon=BLO, gal=BAK)


def rr(hz, hy, r, n=5):
    """zamknięty obrys zaokrąglonego prostokąta (z, y), od +z ku +y"""
    r = min(r, hz, hy); o = []
    for k, (cz, cy) in enumerate(((hz - r, hy - r), (r - hz, hy - r), (r - hz, r - hy), (hz - r, r - hy))):
        a = np.linspace(k * np.pi / 2, (k + 1) * np.pi / 2, n); o += [(cz + r * np.cos(t), cy + r * np.sin(t)) for t in a]
    return np.array(o + [o[0]])


def zew(c, G, slot, ref=None):
    """płat zwrócony na zewnątrz: od punktu ref albo (bez ref) ku kierowcy, czyli w stronę -x"""
    G = np.asarray(G, float); g = np.cross(G[1:, :-1] - G[:-1, :-1], G[:-1, 1:] - G[:-1, :-1]); w = -g[..., 0] if ref is None else (g * (G[:-1, :-1] - np.asarray(ref, float))).sum(-1); c.surf(G, slot, flip=w.sum() < 0)


def plyta(c, xa, xb, z, y, hz, hy, r, slot, b=0.0015, back=False):
    """zaokrąglona płytka lub puszka: lico przy xa (ku kierowcy), grubość do xb, sfazowana krawędź b"""
    f = lambda x, d: np.stack([np.full(len(o0), x), y + rr(hz - d, hy - d, max(r - d, 1e-4))[:, 1], z + rr(hz - d, hy - d, max(r - d, 1e-4))[:, 0]], -1); o0 = rr(hz, hy, r); m = np.stack([np.full(len(o0), xa), np.full(len(o0), y), np.full(len(o0), z)], -1)
    face, ref = f(xa, b), ((xa + xb) / 2, y, z); zew(c, np.stack([m + (face - m) * 0.002, m + (face - m) * 0.5, face]), slot)
    zew(c, np.stack([f(xa, b), f(xa + b * 0.3, b * 0.3), f(xa + b, 0)]), slot, ref); zew(c, np.stack([f(xa + b, 0), f(xb, 0)]), slot, ref)
    if back: g = f(xb, 0); m = np.stack([np.full(len(o0), xb), np.full(len(o0), y), np.full(len(o0), z)], -1); zew(c, np.stack([m + (g - m) * 0.002, g]), slot, ref)


def ramka(c, x, z, y, hz, hy, r, w, slot, seg=6):
    """okrągły wałek dookoła zaokrąglonego prostokąta"""
    o = rr(hz, hy, r); P = np.stack([np.full(len(o), x), y + o[:, 1], z + o[:, 0]], -1)[:-1]; t = np.roll(P, -1, 0) - np.roll(P, 1, 0); t /= np.linalg.norm(t, axis=1, keepdims=True); n = np.cross(t, [1.0, 0, 0]); a = np.linspace(0, 2 * np.pi, seg + 1)
    G = P[:, None] + w * (np.cos(a)[None, :, None] * n[:, None] + np.sin(a)[None, :, None] * np.array([1.0, 0, 0])[None, None]); G = np.concatenate([G, G[:1]]); g = np.cross(G[1, 0] - G[0, 0], G[0, 1] - G[0, 0]); c.surf(G, slot, wrap=True, flip=(g * (G[0, 0] - P[0])).sum() < 0)


def galka(c, x, y, z, slot, r=0.0072, l=0.017, ring=CHR):
    """gałka na trzpieniu wystająca ku kierowcy, z rozetą"""
    c.lathe([(0.001, r * 1.25), (-0.0015, r * 1.2), (-0.0025, r * 0.6)], ring, (x, y, z), 'x', 16, out=-1); c.tube([(x, y, z), (x - l * 0.7, y, z)], 0.0022, CHR, 8)
    c.lathe([(-l * 0.45, r * 0.45), (-l * 0.60, r * 0.92), (-l * 0.78, r), (-l * 0.93, r * 0.82), (-l, r * 0.40), (-l * 1.01, 0.0004)], slot, (x, y, z), 'x', 16, out=0)


def sruba(c, x, y, z, r=0.0022): c.lathe([(0.0005, r * 1.1), (-0.0009, r), (-0.0013, 0.0003)], CHR, (x, y, z), 'x', 8, out=-1); c.box(x - 0.00145, y - 0.0003, z - r * 0.8, x - 0.0012, y + 0.0003, z + r * 0.8, CIE)


def puszka(c, xd, yd, zd, s):
    """owalna puszka pięciu zegarów na kolumnie kierownicy, pochylona do oczu"""
    n0 = len(c.P); hz, hy = 0.0825, 0.0420; a = np.linspace(0, 2 * np.pi, 61); O = np.stack([hz * np.sign(np.cos(a)) * np.abs(np.cos(a)) ** 0.50, hy * np.sign(np.sin(a)) * np.abs(np.sin(a)) ** 0.58], -1)
    ring = lambda k, x: np.stack([np.full(61, xd + x), yd + O[:, 1] * k, zd + O[:, 0] * k], -1)
    zew(c, np.stack([ring(0.001, 0.0), ring(0.5, 0.0), ring(0.955, 0.0)]), DRE if s['pas'] == DRE else GIL if s['pas'] == GIL else BLO)
    zew(c, np.stack([ring(0.955, 0.0), ring(0.962, -0.0045), ring(0.985, -0.0062), ring(1.012, -0.0050), ring(1.022, 0.0)]), CHR); zew(c, np.stack([ring(1.022, 0.0), ring(1.030, 0.010), ring(1.020, 0.026), ring(0.95, 0.040), ring(0.80, 0.050)]), BLO, (xd + 0.02, yd, zd))
    t = np.linspace(0.10 * np.pi, 0.90 * np.pi, 25)  # daszek przeciw odblaskom
    V = lambda k, x: np.stack([np.full(25, xd + x), yd + k * hy * np.abs(np.sin(t)) ** 0.58, zd + k * hz * np.sign(np.cos(t)) * np.abs(np.cos(t)) ** 0.50], -1); c.both(np.stack([V(1.02, 0.002), V(1.05, -0.010), V(1.055, -0.017)]), BLO)
    for z, y, r in ZEGARY:
        c.lathe([(0.003, r * 1.17), (-0.0045, r * 1.16), (-0.0085, r * 1.10), (-0.0098, r * 1.04), (-0.0085, r * 0.985), (-0.0050, r * 0.965)], CHR, (xd, yd + y, zd + z), 'x', 36, out=-1); c.lathe([(-0.0045, r * 0.97), (-0.0045, 0.0003)], CIE, (xd, yd + y, zd + z), 'x', 24, out=-1)
    for z, y in ((0.0, 0.0362), (-0.0315, -0.0305), (0.0315, -0.0305)): sruba(c, xd - 0.0003, yd + y, zd + z, 0.0017)
    ct, st = np.cos(TILT), np.sin(TILT); T = np.array([[ct, st, 0], [-st, ct, 0], [0, 0, 1]]); pv = np.array([xd, yd, 0])
    for q in range(n0, len(c.P)): c.P[q] = (c.P[q] - pv) @ T.T + pv; c.N[q] = c.N[q] @ T.T


def pedal(c, x, y, z, hy, hz, slot=GUM):
    """gumowa nakładka z żeberkami na chromowanym ramieniu, pochylona"""
    n0 = len(c.P); plyta(c, x, x + 0.006, z, y, hz, hy, 0.004, slot)
    for k in np.linspace(-hy + 0.005, hy - 0.005, 5): c.box(x - 0.0012, y + k - 0.0009, z - hz + 0.003, x + 0.001, y + k + 0.0009, z + hz - 0.003, slot)
    T = np.array([[np.cos(0.5), np.sin(0.5), 0], [-np.sin(0.5), np.cos(0.5), 0], [0, 0, 1]]); pv = np.array([x, y, 0])
    for q in range(n0, len(c.P)): c.P[q] = (c.P[q] - pv) @ T.T + pv; c.N[q] = c.N[q] @ T.T


def kokpit(c, h, s):
    """c: nowa siatka kokpitu, h: gotowe auto (kabina i trafianie w jego ścianki), s: styl"""
    import trimesh
    cab = h.cab; benches, up, xw, zd = h.kab; x1, bl, hw = cab.x1 - 0.013, cab.belt, cab.hw - 0.03; P, N, F, S = h.done(); ok = (S[F[:, 0]] % 16) != 3; m = trimesh.Trimesh(P, F[ok], process=False)
    def hit(o, d):
        l, r, _ = m.ray.intersects_location(np.array([o], float), np.array([d], float), multiple_hits=False); return l[0] if len(l) else None
    face = lambda y: np.interp(y, [bl - 0.105, bl - 0.040, bl - 0.012], [x1 - 0.0600, x1 - 0.0660, x1 - 0.0600]) - 0.0004  # lico deski na wysokości y
    puszka(c, h.desk[0], h.desk[1], zd, s); xf = face(bl - 0.06)
    # pas ozdobny na całą szerokość deski, z chromowaną listwą
    ys = np.linspace(bl - 0.108, bl - 0.016, 9); zs = np.linspace(-hw + 0.006, hw - 0.006, 25); c.surf(np.array([[(face(y) - 0.0009, y, z) for z in zs] for y in ys[::-1]]), s['pas'], flip=False)
    for y in (bl - 0.109, bl - 0.0155): c.tube([(face(y) - 0.0012, y, z) for z in zs], 0.0019, CHR, 6)
    c.tube([(x1 - 0.052, bl - 0.0005, z) for z in zs], np.r_[0.004, np.full(23, 0.0085), 0.004], WNE, 10)  # skórzany wałek na krawędzi
    # konsola: stacyjka z kluczykiem, starter, zegar, cztery gałki
    plyta(c, xf - 0.0040, xf + 0.001, 0.0, bl - 0.0625, 0.0740, 0.0440, 0.012, s['kon']); ramka(c, xf - 0.0036, 0.0, bl - 0.0625, 0.0740, 0.0440, 0.012, 0.0016, CHR); x = xf - 0.0040
    c.lathe([(0.002, 0.0255), (-0.004, 0.0250), (-0.0075, 0.0235), (-0.0082, 0.0222), (-0.0060, 0.0212)], CHR, (x, bl - 0.0455, 0.0), 'x', 32, out=-1); c.lathe([(-0.0050, 0.0215), (-0.0050, 0.0003)], CIE, (x, bl - 0.0455, 0.0), 'x', 24, out=-1)
    c.lathe([(0.001, 0.0085), (-0.0035, 0.0080), (-0.0050, 0.0062), (-0.0050, 0.0003)], CHR, (x, bl - 0.0420, -0.0500), 'x', 18, out=-1); c.box(x - 0.0053, bl - 0.0465, -0.0506, x - 0.0049, bl - 0.0375, -0.0494, CIE)
    with c.on(1):  # kluczyk z breloczkiem: tylko gdy auto ma kluczyki
        c.box(x - 0.0115, bl - 0.0450, -0.0506, x - 0.0045, bl - 0.0390, -0.0494, MOS); c.lathe([(-0.0009, 0.0003), (-0.0009, 0.0062), (0.0009, 0.0062), (0.0009, 0.0003)], MOS, (x - 0.0165, bl - 0.0420, -0.0500), 'z', 18); ramka(c, x - 0.0165, -0.0500, bl - 0.0530, 0.0050, 0.0075, 0.0048, 0.0006, CHR)
        plyta(c, x - 0.0180, x - 0.0155, -0.0500, bl - 0.0690, 0.0058, 0.0100, 0.003, WNE, back=True); c.lathe([(-0.0186, 0.0003), (-0.0186, 0.0026), (-0.0176, 0.0030)], MOS, (x, bl - 0.0680, -0.0500), 'x', 10, out=-1)
    with c.on(2):  # wyrwane przewody: auto odpalone na krótko
        for k, (dz, dy, sl) in enumerate(((-0.012, -0.034, CZE), (0.004, -0.044, BLO), (0.015, -0.030, MOS))):
            q = np.array([[xf + 0.004, bl - 0.112, -0.0500 + dz * 0.4], [xf - 0.006, bl - 0.122, -0.0500 + dz * 0.8], [xf - 0.012 - 0.004 * k, bl - 0.118 + dy * 0.7, -0.0500 + dz * 1.4], [xf - 0.009 - 0.005 * k, bl - 0.118 + dy, -0.0500 + dz * 1.9]]); t = np.linspace(0, 1, 9)[:, None]; b = [q[0] * (1 - t) ** 3 + 3 * q[1] * t * (1 - t) ** 2 + 3 * q[2] * t ** 2 * (1 - t) + q[3] * t ** 3][0]; c.tube(b, 0.0015, sl, 6); c.tube([b[-1], b[-1] + (b[-1] - b[-2]) * 0.35 + [0, -0.004, 0]], 0.0007, MOS, 5)
    c.lathe([(0.001, 0.0095), (-0.0030, 0.0090), (-0.0045, 0.0070)], CHR, (x, bl - 0.0420, 0.0500), 'x', 18, out=-1); c.lathe([(-0.0030, 0.0068), (-0.0080, 0.0064), (-0.0095, 0.0045), (-0.0098, 0.0003)], CZE if s.get('uchwyt') else BLO, (x, bl - 0.0420, 0.0500), 'x', 18, out=-1)
    for k, z in enumerate((-0.0555, -0.0190, 0.0190, 0.0555)): galka(c, x, bl - 0.0890, z, s['gal'])
    for z in (-0.068, 0.068):
        for y in (bl - 0.0245, bl - 0.1005): sruba(c, x, y, z)
    for z in (-0.248, -0.215): galka(c, xf, bl - 0.0650, z, s['gal'], 0.0066)
    # schowek z ramką, zamkiem i uchwytem; tabliczka marki (napis kładzie gra)
    plyta(c, xf - 0.0032, xf + 0.001, 0.200, bl - 0.0660, 0.0760, 0.0330, 0.007, s['pas'] if s['pas'] != GIL else BLO); ramka(c, xf - 0.0028, 0.200, bl - 0.0660, 0.0760, 0.0330, 0.007, 0.0013, CHR)
    c.lathe([(0.001, 0.0072), (-0.004, 0.0068), (-0.0055, 0.0050), (-0.0055, 0.0003)], CHR, (xf - 0.003, bl - 0.0880, 0.200), 'x', 16, out=-1); c.box(xf - 0.0088, bl - 0.0905, 0.1996, xf - 0.0083, bl - 0.0855, 0.2004, CIE)
    if s.get('uchwyt'): c.tube([(xf, bl - 0.022, 0.130), (xf - 0.018, bl - 0.021, 0.136), (xf - 0.020, bl - 0.021, 0.20), (xf - 0.018, bl - 0.021, 0.264), (xf, bl - 0.022, 0.270)], 0.0042, CHR, 10); c.tube([(xf - 0.020, bl - 0.021, z) for z in (0.155, 0.17, 0.20, 0.23, 0.245)], [0.0045, 0.0062, 0.0064, 0.0062, 0.0045], KOS, 12)
    if s.get('radio'):  # odbiornik pod konsolą: głośnik za żaluzją, skala i dwa pokrętła
        y = bl - 0.142; plyta(c, xf - 0.012, xf + 0.050, 0.0, y, 0.0640, 0.0260, 0.010, BAK); ramka(c, xf - 0.0112, 0.0, y, 0.0600, 0.0225, 0.008, 0.0012, MOS)
        for k in range(7): c.box(xf - 0.0132, y - 0.016 + k * 0.0052, -0.0480, xf - 0.0118, y - 0.0135 + k * 0.0052, -0.0050, MOS)
        plyta(c, xf - 0.0130, xf - 0.011, 0.0265, y + 0.0065, 0.0215, 0.0065, 0.003, PAP); c.box(xf - 0.0136, y + 0.001, 0.0180, xf - 0.0131, y + 0.012, 0.0188, CZE)
        for z in (0.0150, 0.0390): galka(c, xf - 0.012, y - 0.0110, z, KOS, 0.0058, 0.011, MOS)
    if s.get('odbiornik'):  # policyjny odbiornik: jednokierunkowe radio na falach średnich, z głośnikiem i lampką
        y = bl - 0.146; plyta(c, xf - 0.026, xf + 0.050, 0.02, y, 0.0880, 0.0320, 0.006, GUM); [c.lathe([(-0.0265, r), (-0.0280, r - 0.0012), (-0.0265, r - 0.0024)], CHR, (xf, y, -0.030), 'x', 24, out=-1) for r in (0.0250, 0.0190, 0.0130, 0.0070)]
        for z in (0.0300, 0.0550, 0.0800): galka(c, xf - 0.026, y - 0.0110, z, BAK, 0.0066, 0.012)
        c.lathe([(-0.026, 0.0052), (-0.029, 0.0050), (-0.031, 0.0036), (-0.032, 0.0003)], CZE, (xf, y + 0.0140, 0.0800), 'x', 14, out=-1); plyta(c, xf - 0.0275, xf - 0.025, 0.0430, y + 0.0140, 0.0200, 0.0075, 0.003, PAP)
    # listwa pod szybą, słupki i wycieraczka
    if cab.wind:
        fx = lambda y: cab.x1 - float(cab.hp(y)) * cab.lean - 0.0175; w = min(cab.wind if cab.wind > 0.05 else 0.27, cab.hw - 0.05); y0, y1 = bl + 0.014, cab.sh - 0.010; mat = DRE if s['pas'] in (DRE, GIL) else BLO
        for a, b in (((y0, -w), (y0, w)), ((y1, -w), (y1, w))): c.tube([(fx(a[0]), a[0], z) for z in np.linspace(a[1], b[1], 9)], 0.0062, mat, 10)
        for z in (-w, w): c.tube([(fx(y), y, z) for y in np.linspace(y0, y1, 5)], 0.0062, mat, 10)
        for z in (-w, w):
            for y in (y0, y1): c.lathe([(-0.0062, 0.0003), (-0.0055, 0.0045), (0, 0.0070), (0.0055, 0.0045), (0.0062, 0.0003)], CHR, (fx(y), y, z), 'x', 12)
        for l, r_ in cab.wins[:1]:  # drewniane listwy wokół okna w drzwiach
            for sd in (1, -1):
                w_ = lambda x, y: (x, y, sd * (cab.z(y) - 0.0165)); a, b, e, g = (r_ - 0.004, y0 + 0.004), (l + 0.004, y0 + 0.004), (l + 0.004, y1 - 0.002), (r_ - 0.004, y1 - 0.002)
                c.part = 4 if sd > 0 else 3  # znika, gdy drzwi są otwarte
                for p0, p1 in ((a, b), (b, e), (e, g), (g, a)): c.tube([w_(p0[0] + (p1[0] - p0[0]) * t, p0[1] + (p1[1] - p0[1]) * t) for t in np.linspace(0, 1, 5)], 0.0058, mat, 8)
                for q in (a, b, e, g): c.lathe([(-0.0058, 0.0003), (-0.004, 0.0052), (0, 0.0062), (0.004, 0.0052), (0.0058, 0.0003)], mat, w_(*q), 'z', 10)
                c.part = 0
        c.tube([(x1 - 0.020, bl + 0.008, z) for z in np.linspace(-hw + 0.01, hw - 0.01, 7)], 0.0030, CHR, 6)
        plyta(c, fx(y1) - 0.022, fx(y1) + 0.004, zd, y1 + 0.004, 0.0190, 0.0110, 0.004, BLO); galka(c, fx(y1) - 0.022, y1 + 0.004, zd + 0.008, s['gal'], 0.0046, 0.010); c.tube([(fx(y1) - 0.020, y1 + 0.006, zd - 0.010), (fx(y1) - 0.026, y1 - 0.012, zd - 0.014)], 0.0014, CHR, 5)
        # osłona przeciwsłoneczna: podniesiona pod sam sufit, na chromowanym pręcie
        a, b = hit((x1 - 0.10, cab.sh, zd), (0, 1, 0)), hit((x1 - 0.045, cab.sh - 0.02, zd), (0, 1, 0))
        if a is not None and b is not None:
            q0, q1 = b - [0.004, 0.012, 0], a - [0.006, 0.010, 0]; d = q1 - q0; d /= np.linalg.norm(d); u = np.array([d[1], -d[0], 0]); u *= np.sign(-u[1]) or 1; L = min(0.062, np.linalg.norm(a - b)); o = rr(0.092, L / 2, 0.012); mid = q0 + d * (L / 2 + 0.004)
            Q = lambda k, t: mid + d * (o[:, 1:2] * k) + np.array([0, 0, 1.0]) * (o[:, :1] * k) + u * t; g0 = np.stack([Q(0.002, 0.004), Q(0.6, 0.004), Q(0.95, 0.0035), Q(1.0, 0.0), Q(0.95, -0.003)]); e = np.cross(g0[1, 0] - g0[0, 0], g0[0, 1] - g0[0, 0]); c.both(g0, TAP)
            c.tube([q0 + [0, -0.002, z] for z in (-0.105, 0.0, 0.105)], 0.0022, CHR, 6)
        # ożebrowanie podsufitki i lampka w suficie
        for xr in np.linspace(cab.x1 - 0.17, max(cab.x0 + 0.16, cab.x1 - 0.75), 4):
            p = [hit((xr, cab.sh, z), (0, 1, 0)) for z in np.linspace(-cab.hw + 0.10, cab.hw - 0.10, 13)]
            if all(v is not None for v in p): c.tube([v - [0, 0.0012, 0] for v in p], 0.0022, TAP, 5)
        r = hit((cab.x1 - 0.36, cab.sh, 0.0), (0, 1, 0))
        if r is not None: c.lathe([(0.0, 0.030), (-0.004, 0.029), (-0.007, 0.025)], CHR, tuple(r), 'y', 24); c.lathe([(-0.005, 0.0255), (-0.012, 0.0215), (-0.017, 0.012), (-0.0185, 0.0003)], SZK, tuple(r), 'y', 20)
    # tapicerka drzwi: pikowany panel ze skóry z chromowaną listwą, klamka z rozetą i kieszeń na mapy
    if cab.door:
        d0, d1, dy = cab.door[:3]; xa, xb, ya, yb = d0 + 0.020, d1 - 0.020, max(dy + 0.030, 0.262), bl - 0.128
        for sd in (1, -1):
            c.part = 4 if sd > 0 else 3; w_ = lambda x, y, t=0.0165: (x, y, sd * (cab.z(y) - t)); yy = np.linspace(ya, yb, 6); np_ = max(4, int((xb - xa) / 0.030)); xx = np.linspace(xa, xb, np_ * 6 + 1); G = np.array([[w_(x, y, 0.0150 + 0.0052 * abs(np.sin(np.pi * (x - xa) / (xb - xa) * np_)) ** 0.5) for x in xx] for y in yy])
            g = np.cross(G[1:, :-1] - G[:-1, :-1], G[:-1, 1:] - G[:-1, :-1]); c.surf(G, WNE, flip=g[..., 2].sum() * sd > 0)
            for y in (ya, yb): c.tube([w_(x, y, 0.0208) for x in np.linspace(xa, xb, 7)], 0.0026, CHR, 6)
            for x in (xa, xb): c.tube([w_(x, y, 0.0208) for y in yy], 0.0026, CHR, 6)
            z = sd * (cab.z(bl - 0.075) - 0.015); x = xa + 0.012; c.lathe([(0, 0.0095), (-sd * 0.004, 0.0090), (-sd * 0.007, 0.0050)], CHR, (x, bl - 0.075, z), 'z', 14, out=0); c.tube([(x, bl - 0.075, z - sd * 0.007), (x + 0.018, bl - 0.077, z - sd * 0.011), (x + 0.036, bl - 0.080, z - sd * 0.009)], [0.0040, 0.0034, 0.0026], CHR, 8)
        c.part = 0
    # lusterko: sama ramka i ramię, obrócone do oczu kierowcy; taflę z odbiciem rysuje gra
    x, y, z, hz, hy, nx, ny, nz = lustro(cab, h.kab, h.bio); n = np.array([nx, ny, nz]); u = np.cross(-n, [0, 1.0, 0]); u /= np.linalg.norm(u); v = np.cross(n, u); o = np.array([x, y, z]); e = o - n * 0.008; top = np.array([x + 0.030, y + hy + 0.022, z]) if cab.wind else np.array([x + 0.010, y - 0.055, z])
    c.tube([e, (e + top) / 2 + [0.004, 0, 0], top], 0.0032, CHR, 8); c.lathe([(-0.005, 0.0003), (-0.004, 0.0048), (0.0, 0.0060), (0.004, 0.0048), (0.005, 0.0003)], CHR, tuple(e), 'x', 12); n0 = len(c.P)
    plyta(c, 0.0005, 0.0090, 0.0, 0.0, hz + 0.0040, hy + 0.0040, 0.0125, BLO, back=True); ramka(c, 0.0004, 0.0, 0.0, hz + 0.0026, hy + 0.0026, 0.0115, 0.0024, CHR, 8); M = np.stack([-n, v, u])
    for q in range(n0, len(c.P)): c.P[q] = c.P[q] @ M + o; c.N[q] = c.N[q] @ M
    if s.get('taks'):  # taksometr: skrzynka na desce, chorągiewka „FOR HIRE” w dół i okienko opłaty (cyfry kładzie gra)
        y = bl + 0.036; xt_ = xf + 0.012; plyta(c, xt_ - 0.004, xt_ + 0.045, 0.135, y, 0.0440, 0.0300, 0.006, BLO, back=True); ramka(c, xt_ - 0.0036, 0.135, y, 0.0440, 0.0300, 0.006, 0.0014, CHR); plyta(c, xt_ - 0.0050, xt_ - 0.003, 0.135, y + 0.006, 0.0300, 0.0100, 0.002, CIE); ramka(c, xt_ - 0.0050, 0.135, y + 0.006, 0.0300, 0.0100, 0.002, 0.0010, MOS)
        c.tube([(xt_ + 0.020, y + 0.022, 0.180), (xt_ + 0.020, y + 0.022, 0.194)], 0.0040, CHR, 8); c.tube([(xt_ + 0.020, y + 0.022, 0.192), (xt_ - 0.002, y - 0.004, 0.194)], 0.0022, CHR, 6); plyta(c, xt_ - 0.022, xt_ - 0.020, 0.194, y - 0.014, 0.0190, 0.0110, 0.003, CZE, back=True)
    if s.get('medal'): c.lathe([(0.0008, 0.0100), (-0.0012, 0.0100), (-0.0018, 0.0090), (-0.0012, 0.0080), (-0.0012, 0.0003)], MOS, (xf - 0.0015, bl - 0.0400, 0.0930), 'x', 24, out=-1); c.lathe([(-0.0012, 0.0062), (-0.0022, 0.0040), (-0.0026, 0.0003)], MOS, (xf - 0.0015, bl - 0.0410, 0.0930), 'x', 16, out=-1)  # medalik świętego Krzysztofa
    c.kok = (xf, bl)
    # kolumna kierownicy: mosiężny kołnierz i dźwigienki zapłonu i gazu ręcznego
    ys = bl - 0.005 + (0.0 if cab.wind else 0.020); q = np.array([h.kier[0] + 0.004, h.kier[1], zd]); e = np.array([x1 - 0.002, ys - 0.082, zd]); d = (e - q) / np.linalg.norm(e - q); c.tube([q + d * t for t in (0.012, 0.020, 0.034, 0.040)], [0.0105, 0.0125, 0.0125, 0.0100], CHR, 14); c.tube([q + d * t for t in (0.040, 0.085)], 0.0098, BLO, 14)
    for sd, a in ((-1, 0.030), (1, 0.030)): t = q + d * a; c.tube([t, t + [-0.004, 0.006, sd * 0.030], t + [-0.006, 0.007, sd * 0.040]], [0.0022, 0.0020, 0.0018], CHR, 6); c.lathe([(-0.004, 0.0003), (-0.003, 0.0042), (0.0, 0.0052), (0.003, 0.0042), (0.004, 0.0003)], s['gal'], tuple(t + [-0.006, 0.007, sd * 0.043]), 'z', 10)
    # podłoga: guma z żeberkami, pedały, lewarek z gałką i hamulec ręczny
    fl = 0.246; xt = x1 - 0.045
    for z in np.linspace(-hw + 0.03, hw - 0.03, 22): c.box(xw - 0.10, fl, z - 0.0016, xt - 0.02, fl + 0.0018, z + 0.0016, GUM)
    for z in (-0.050, 0.012): pedal(c, xt - 0.006, 0.300, zd + z, 0.017, 0.0150); c.tube([(xt + 0.002, 0.300, zd + z), (xt + 0.030, 0.330, zd + z), (xt + 0.040, 0.350, zd + z)], 0.0040, CHR, 8)
    pedal(c, xt - 0.004, 0.292, zd + 0.062, 0.030, 0.0120)
    p = [(xw - 0.015, fl, 0.0), (xw - 0.032, 0.335, -0.004), (xw - 0.070, 0.405, -0.018), (xw - 0.082, 0.432, -0.024)]; c.tube(np.array(p), [0.0052, 0.0046, 0.0042, 0.0040], CHR, 10); c.lathe([(-0.014, 0.0003), (-0.012, 0.0080), (-0.004, 0.0128), (0.004, 0.0134), (0.011, 0.0100), (0.0145, 0.0040), (0.015, 0.0003)], KOS if s['gal'] == KOS else BLO, (xw - 0.084, 0.444, -0.026), 'y', 18)
    c.lathe([(0, 0.030), (0.006, 0.029), (0.012, 0.022), (0.018, 0.021), (0.024, 0.014), (0.030, 0.013), (0.036, 0.007), (0.038, 0.0055)], GUM, (xw - 0.015, fl, 0), 'y', 18)
    c.tube([(xw + 0.004, fl, 0.045), (xw - 0.052, 0.360, 0.049)], 0.0045, CHR, 8); c.tube([(xw - 0.052, 0.360, 0.049), (xw - 0.074, 0.405, 0.051)], [0.0062, 0.0068], BLO, 10); c.lathe([(0, 0.0040), (0.005, 0.0036), (0.006, 0.0003)], CHR, (xw - 0.0745, 0.406, 0.051), 'y', 10)
    c.extra = (P, F[ok])


def lustro(cab, kab, bio):
    """tafla lusterka: środek x, y, z, pół szerokości i wysokości, normalna: dwusieczna między okiem kierowcy a widokiem za autem"""
    x, y, hz, hy = (cab.x1 - 0.013 - 0.040, cab.sh - 0.036, 0.0560, 0.0135) if cab.wind else (cab.x1 - 0.013 - 0.055, cab.belt + getattr(cab, 'lust', 0.200), 0.0500, 0.0120); c = np.array([x, y, 0.0]); e = np.array([kab[0] + 0.115, bio + 0.300, kab[3]]) - c; r = np.array([-3.0, -0.10, 0.0])
    n = e / np.linalg.norm(e) + r / np.linalg.norm(r); n /= np.linalg.norm(n); return (x, y, 0.0, hz, hy, *n)
