"""Szczegółowe kokpity (osobne siatki D_NAZWA): puszka zegarów, konsola z gałkami i stacyjką, schowek, zegar, radio, osłony, lusterko, listwy, pedały.
Gra rysuje je tylko z bliska (src/kokpit.c), tarcze zegarów, napisy i wskazówki dokłada sama w miejscach zapisanych w src/auta_dane.h. Wystrój każdego modelu opisuje wnetrza.py."""
import numpy as np

import wnetrza as WN
from wnetrza import LAK, BLO, CHR, SZY, GUM, CIE, WNE, KOS, BAK, DRE, GIL, MOS, SZK, CZE, TAP, PAP
# lakier nadwozia, czarna emalia, chrom, szkło, guma, cień, skóra, kość słoniowa, brązowy bakelit, orzech, giloszowana blacha, mosiądz, mleczne szkło, czerwień, sukno, papier
TILT = 0.30
GLEB = 0.0048  # tarcza leży tyle przed licem obudowy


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


def obrys(o, n=73):
    """zamknięty obrys obudowy zegarów (z, y); wykładniki 0 = wachlarz: kopuła u góry, prosta podstawa"""
    hz, hy, ez, ey = o; a = np.linspace(0, 2 * np.pi, n); co, si = np.cos(a), np.sin(a); f = lambda v, e: np.sign(v) * np.abs(v) ** e
    if ez: return np.stack([hz * f(co, ez), hy * f(si, ey)], -1)
    return np.stack([hz * np.where(si >= 0, f(co, 0.62), f(co, 0.22)), hy * np.where(si >= 0, f(si, 0.90), f(si, 0.22))], -1)


def obrecz(c, x, y, z, r, slot, czarna=False):
    """obrączka małego albo dużego zegara z ciemnym dnem"""
    c.lathe([(0.003, r * 1.17), (-0.0045, r * 1.16), (-0.0085, r * 1.10), (-0.0098, r * 1.04), (-0.0085, r * 0.985), (-0.0050, r * 0.965)], slot, (x, y, z), 'x', 36, out=-1); c.lathe([(-0.0045, r * 0.97), (-0.0045, 0.0003)], CIE, (x, y, z), 'x', 24, out=-1)


def puszka(c, xd, yd, zd, s):
    """zegary na desce, pochylone do oczu: wspólna obudowa w kilku kształtach albo osobne puszki jak w wozie sportowym"""
    n0 = len(c.P); U = WN.UKLAD[s['uk']]; ram = s.get('ramki', CHR); ct, st = np.cos(TILT), np.sin(TILT)
    if U.get('tuby'):
        for k, z, y, r in U['zeg']:
            c.lathe([(0.0500, r * 0.62), (0.0420, r * 0.92), (0.0300, r * 1.08), (0.0020, r * 1.17)], BLO if s['lico'] != GIL else s['deska'] if s['deska'] == BLO else CHR, (xd, yd + y, zd + z), 'x', 36, out=-1); obrecz(c, xd, yd + y, zd + z, r, ram)
            t = np.linspace(0.16 * np.pi, 0.84 * np.pi, 19); V = lambda q, x: np.stack([np.full(19, xd + x), yd + y + q * r * np.sin(t), zd + z + q * r * np.cos(t)], -1); c.both(np.stack([V(1.17, 0.002), V(1.20, -0.011), V(1.20, -0.020)]), BLO)  # daszek
            for dz in (-0.30, 0.30): c.tube([(xd + 0.016, yd + y - r * 1.02, zd + z + dz * r), (xd + 0.020, yd - 0.062, zd + z + dz * r * 1.2)], 0.0036, ram, 8)
        zz = [z for _, z, _, _ in U['zeg']]
        if len(zz) > 1: c.tube([(xd + 0.018, yd - 0.030, zd + z) for z in np.linspace(min(zz), max(zz), 5)], 0.0040, ram, 8)
    else:
        O = obrys(U['o']); n = len(O); hz, hy = U['o'][:2]; ring = lambda k, x: np.stack([np.full(n, xd + x), yd + O[:, 1] * k, zd + O[:, 0] * k], -1); blk = s['uk'] == 'blacha'
        zew(c, np.stack([ring(0.001, 0.0), ring(0.5, 0.0), ring(0.955, 0.0)]), s['lico'])
        zew(c, np.stack([ring(0.955, 0.0), ring(0.962, -0.0045), ring(0.985, -0.0062), ring(1.012, -0.0050), ring(1.022, 0.0)]), BLO if blk else ram)
        zew(c, np.stack([ring(1.022, 0.0), ring(1.030, 0.010), ring(1.020, 0.026), ring(0.95, 0.040), ring(0.80, 0.050)]), LAK if blk and s['deska'] == LAK else BLO, (xd + 0.02, yd, zd))
        w = O[(O[:, 1] > (0.25 if U['o'][2] else 0.02) * hy)]; m = len(w); V = lambda k, x: np.stack([np.full(m, xd + x), yd + k * w[:, 1], zd + k * w[:, 0]], -1); c.both(np.stack([V(1.02, 0.002), V(1.05, -0.010), V(1.055, -0.017)]), BLO)  # daszek przeciw odblaskom
        for k, z, y, r in U['zeg']:
            if k != WN.LUK: obrecz(c, xd, yd + y, zd + z, r, ram); continue
            t = np.linspace(0, np.pi, 41); L = np.concatenate([np.stack([1.05 * r * np.cos(t), 1.03 * r * np.sin(t)], -1), [[-1.05 * r, -0.10 * r], [-0.5 * r, -0.115 * r], [0, -0.115 * r], [0.5 * r, -0.115 * r], [1.05 * r, -0.10 * r], [1.05 * r, 0]]]); Q = lambda q, x: np.stack([np.full(len(L), xd + x), yd + y + L[:, 1] * q, zd + z + L[:, 0] * q], -1)
            ref = (xd + 0.03, yd + y, zd + z); zew(c, np.stack([Q(1.07, 0.003), Q(1.065, -0.0045), Q(1.035, -0.0090), Q(1.0, -0.0085), Q(0.985, -0.0045)]), ram, ref); zew(c, np.stack([Q(0.001, -0.0044), Q(0.99, -0.0044)]), CIE)
        for z, y in ((0.0, hy * 0.90), (-0.38 * hz, -hy * 0.84), (0.38 * hz, -hy * 0.84)) if s['uk'] in ('owal', 'trojka') else ((-0.93 * hz, hy * 0.86), (0.93 * hz, hy * 0.86), (-0.93 * hz, -hy * 0.86), (0.93 * hz, -hy * 0.86)) if blk else (): sruba(c, xd - 0.0003, yd + y, zd + z, 0.0017)
    T = np.array([[ct, st, 0], [-st, ct, 0], [0, 0, 1]]); pv = np.array([xd, yd, 0])
    for q in range(n0, len(c.P)): c.P[q] = (c.P[q] - pv) @ T.T + pv; c.N[q] = c.N[q] @ T.T
    for k, z, y, r in U['zeg']: p = T @ np.array([-GLEB, y, 0]) + pv; c.zeg.append((k, p[0], p[1], zd + z, r, TILT))


def pedal(c, x, y, z, hy, hz, slot=GUM, a=0.5):
    """gumowa nakładka z żeberkami na chromowanym ramieniu, pochylona"""
    n0 = len(c.P); plyta(c, x, x + 0.006, z, y, hz, hy, 0.004, slot)
    for k in np.linspace(-hy + 0.005, hy - 0.005, 5): c.box(x - 0.0012, y + k - 0.0009, z - hz + 0.003, x + 0.001, y + k + 0.0009, z + hz - 0.003, slot)
    T = np.array([[np.cos(a), np.sin(a), 0], [-np.sin(a), np.cos(a), 0], [0, 0, 1]]); pv = np.array([x, y, 0])
    for q in range(n0, len(c.P)): c.P[q] = (c.P[q] - pv) @ T.T + pv; c.N[q] = c.N[q] @ T.T


def stacyjka(c, xf, bl, x, y, z, ram):
    """zamek z kluczykiem (część 1: gdy auto ma kluczyki) albo wyrwane przewody (część 2: odpalone na krótko)"""
    c.lathe([(0.001, 0.0085), (-0.0035, 0.0080), (-0.0050, 0.0062), (-0.0050, 0.0003)], ram, (x, y, z), 'x', 18, out=-1); c.box(x - 0.0053, y - 0.0045, z - 0.0006, x - 0.0049, y + 0.0045, z + 0.0006, CIE)
    with c.on(1):
        c.box(x - 0.0115, y - 0.0030, z - 0.0006, x - 0.0045, y + 0.0030, z + 0.0006, MOS); c.lathe([(-0.0009, 0.0003), (-0.0009, 0.0062), (0.0009, 0.0062), (0.0009, 0.0003)], MOS, (x - 0.0165, y, z), 'z', 18); ramka(c, x - 0.0165, z, y - 0.0110, 0.0050, 0.0075, 0.0048, 0.0006, CHR)
        plyta(c, x - 0.0180, x - 0.0155, z, y - 0.0270, 0.0058, 0.0100, 0.003, WNE, back=True); c.lathe([(-0.0186, 0.0003), (-0.0186, 0.0026), (-0.0176, 0.0030)], MOS, (x, y - 0.0260, z), 'x', 10, out=-1)
    with c.on(2):
        for k, (dz, dy, sl) in enumerate(((-0.012, -0.034, CZE), (0.004, -0.044, BLO), (0.015, -0.030, MOS))):
            q = np.array([[xf + 0.004, bl - 0.112, z + dz * 0.4], [xf - 0.006, bl - 0.122, z + dz * 0.8], [xf - 0.012 - 0.004 * k, bl - 0.118 + dy * 0.7, z + dz * 1.4], [xf - 0.009 - 0.005 * k, bl - 0.118 + dy, z + dz * 1.9]]); t = np.linspace(0, 1, 9)[:, None]
            b = q[0] * (1 - t) ** 3 + 3 * q[1] * t * (1 - t) ** 2 + 3 * q[2] * t ** 2 * (1 - t) + q[3] * t ** 3; c.tube(b, 0.0015, sl, 6); c.tube([b[-1], b[-1] + (b[-1] - b[-2]) * 0.35 + [0, -0.004, 0]], 0.0007, MOS, 5)


def starter(c, x, y, z, ram, slot): c.lathe([(0.001, 0.0095), (-0.0030, 0.0090), (-0.0045, 0.0070)], ram, (x, y, z), 'x', 18, out=-1); c.lathe([(-0.0030, 0.0068), (-0.0080, 0.0064), (-0.0095, 0.0045), (-0.0098, 0.0003)], slot, (x, y, z), 'x', 18, out=-1)


def przelacznik(c, x, y, z, ram, w=1): c.lathe([(0.001, 0.0062), (-0.0022, 0.0058), (-0.0040, 0.0034)], ram, (x, y, z), 'x', 14, out=-1); c.tube([(x - 0.002, y, z), (x - 0.0140, y + 0.0062 * w, z)], [0.0014, 0.0025], ram, 8)


def zegarek(c, x, y, z, r, ram, s):
    c.lathe([(0.002, r * 1.20), (-0.004, r * 1.175), (-0.0075, r * 1.105), (-0.0082, r * 1.042), (-0.0060, r * 0.995)], ram, (x, y, z), 'x', 32, out=-1); c.lathe([(-0.0050, r * 1.01), (-0.0050, 0.0003)], CIE, (x, y, z), 'x', 24, out=-1); c.zeg.append((WN.GOD, x - 0.0053, y, z, r, 0.0))


def konsola(c, s, xf, bl, napis, ram):
    """środek deski: w każdej klasie auta inny"""
    k, x, gal = s['kon'], xf - 0.0040, s['gal']; czp = CZE if s['uk'] in ('duet', 'wyscig', 'wachlarz') else BLO
    if k == 'zwykla':  # płytka z zegarkiem i czterema gałkami
        plyta(c, x, xf + 0.001, 0.0, bl - 0.0625, 0.0740, 0.0440, 0.012, s['kmat']); ramka(c, xf - 0.0036, 0.0, bl - 0.0625, 0.0740, 0.0440, 0.012, 0.0016, ram); zegarek(c, x, bl - 0.0455, 0.0, 0.0213, ram, s); stacyjka(c, xf, bl, x, bl - 0.0420, -0.0500, ram); starter(c, x, bl - 0.0420, 0.0500, ram, czp)
        for i, z in ((WN.LIGHTS, -0.0555), (WN.CHOKE, -0.0190), (WN.THROTTLE, 0.0190), (WN.HEATER, 0.0555)): galka(c, x, bl - 0.0890, z, gal); napis(i, bl - 0.1010, z)
        napis(WN.START, bl - 0.0270, 0.0500); napis(WN.OFFON, bl - 0.0270, -0.0500, 0.0100); [sruba(c, x, y, z) for z in (-0.068, 0.068) for y in (bl - 0.0245, bl - 0.1005)]
    elif k == 'luks':  # duży zegarek w promieniach z chromu, gałki z kości słoniowej
        plyta(c, x, xf + 0.001, 0.0, bl - 0.0625, 0.0880, 0.0445, 0.006, s['kmat']); ramka(c, xf - 0.0036, 0.0, bl - 0.0625, 0.0880, 0.0445, 0.006, 0.0018, ram); zegarek(c, x - 0.001, bl - 0.0500, 0.0, 0.0255, ram, s)
        for sd in (-1, 1):
            for i in range(4): z = sd * (0.0345 + i * 0.0052); c.tube([(x - 0.0004, y, z) for y in (bl - 0.0205 - i * 0.006, bl - 0.0790 + i * 0.006)], 0.0015, ram, 6)
        stacyjka(c, xf, bl, x, bl - 0.0420, -0.0690, ram); starter(c, x, bl - 0.0420, 0.0690, ram, KOS); napis(WN.START, bl - 0.0270, 0.0690); napis(WN.OFFON, bl - 0.0270, -0.0690, 0.0100)
        for i, z in ((WN.LIGHTS, -0.0690), (WN.CHOKE, -0.0240), (WN.DIM, 0.0240), (WN.HEATER, 0.0690)): galka(c, x, bl - 0.0880, z, gal, 0.0068, 0.016, ram); napis(i, bl - 0.1000, z)
    elif k == 'deco':  # trzy schodkowe półki i kwadratowy zegarek
        for i, (hz, y0) in enumerate(((0.0860, 0.0440), (0.0700, 0.0370), (0.0540, 0.0300))): plyta(c, x - 0.0022 * i, xf + 0.001, 0.0, bl - 0.0625, hz, y0, 0.004, s['kmat'] if i & 1 else BLO)
        x -= 0.0044; plyta(c, x - 0.0030, x + 0.001, 0.0, bl - 0.0530, 0.0250, 0.0195, 0.003, ram); zegarek(c, x - 0.0030, bl - 0.0530, 0.0, 0.0168, ram, s); x2 = xf - 0.0062
        stacyjka(c, xf, bl, x2, bl - 0.0480, -0.0620, ram); starter(c, x2, bl - 0.0480, 0.0620, ram, czp); napis(WN.START, bl - 0.0330, 0.0620, x=x2 - 0.0006); napis(WN.OFFON, bl - 0.0330, -0.0620, 0.0080, x=x2 - 0.0006)
        for i, z in ((WN.LIGHTS, -0.0400), (WN.CHOKE, -0.0135), (WN.THROTTLE, 0.0135), (WN.DIM, 0.0400)): galka(c, x, bl - 0.0820, z, gal, 0.0062); napis(i, bl - 0.0905, z, 0.0070, x=x - 0.0006)
    elif k == 'sport':  # rząd małych zegarów nad przełącznikami
        U = WN.UKLAD[s['uk']]['kons']; n = len(U); w = 0.0900 if n > 3 else 0.0760; plyta(c, x, xf + 0.001, 0.0, bl - 0.0625, w, 0.0440, 0.018, s['kmat'] if s['pas'] != s['kmat'] else BLO); ramka(c, xf - 0.0036, 0.0, bl - 0.0625, w, 0.0440, 0.018, 0.0016, ram)
        for i, g in enumerate(U): z = (i - (n - 1) / 2) * 0.0395; r = 0.0158; obrecz(c, x, bl - 0.0425, z, r, ram); c.zeg.append((g, x - GLEB, bl - 0.0425, z, r, 0.0))
        T = (WN.LIGHTS, WN.SIREN, WN.DIM) if 'syrena' in s['dod'] else (WN.MAGNETO, WN.PUMP, WN.LIGHTS) if s['uk'] == 'wyscig' else (WN.LIGHTS, WN.PUMP, WN.DIM); e = w - 0.0190
        stacyjka(c, xf, bl, x, bl - 0.0800, -e, ram); starter(c, x, bl - 0.0800, e, ram, CZE); napis(WN.OFFON, bl - 0.0960, -e, 0.0090); napis(WN.START, bl - 0.0960, e, 0.0084)
        for i, t in enumerate(T): z = (i - 1) * 0.0270; przelacznik(c, x, bl - 0.0790, z, ram, -1 if i & 1 else 1); napis(t, bl - 0.0940, z, 0.0100)
    elif k == 'blacha':  # tłoczona skrzynka: pokrętło świateł, zamek i dwa cięgna
        plyta(c, x, xf + 0.001, 0.0, bl - 0.0640, 0.0580, 0.0330, 0.005, s['kmat']); [sruba(c, x, y, z, 0.0026) for z in (-0.051, 0.051) for y in (bl - 0.0385, bl - 0.0895)]
        c.lathe([(0.001, 0.0130), (-0.004, 0.0125), (-0.006, 0.0100), (-0.006, 0.0003)], BLO if s['kmat'] != BLO else ram, (x, bl - 0.0560, 0.0), 'x', 20, out=-1); c.box(x - 0.0130, bl - 0.0660, -0.0022, x - 0.0055, bl - 0.0460, 0.0022, BAK); stacyjka(c, xf, bl, x, bl - 0.0560, -0.0340, ram); starter(c, x, bl - 0.0560, 0.0340, ram, BLO)
        napis(WN.LIGHTS, bl - 0.0400, 0.0, 0.0100); napis(WN.OFFON, bl - 0.0400, -0.0330, 0.0095); napis(WN.START, bl - 0.0400, 0.0330, 0.0095)
        for i, z in ((WN.CHOKE, -0.0210), (WN.THROTTLE, 0.0210)): galka(c, x, bl - 0.0820, z, gal, 0.0070, 0.020); napis(i, bl - 0.0930, z, 0.0085)
        if 'syrena' in s['dod']: przelacznik(c, x, bl - 0.0800, 0.0, ram); napis(WN.SIREN, bl - 0.0930, 0.0, 0.0085)
    else:  # 'bieda': mała okrągła tabliczka z zamkiem i dwoma cięgnami, nic więcej
        c.lathe([(0.001, 0.0300), (-0.0030, 0.0295), (-0.0040, 0.0275), (-0.0040, 0.0003)], s['kmat'], (xf, bl - 0.0600, 0.0), 'x', 40, out=-1); c.lathe([(-0.0036, 0.0262), (-0.0050, 0.0252), (-0.0040, 0.0242)], ram, (xf, bl - 0.0600, 0.0), 'x', 40, out=-1)
        stacyjka(c, xf, bl, x, bl - 0.0560, 0.0, ram); napis(WN.OFFON, bl - 0.0740, 0.0, 0.0100)
        for i, z in ((WN.CHOKE, -0.0560), (WN.LIGHTS, 0.0560)): galka(c, xf, bl - 0.0600, z, gal, 0.0076, 0.020, ram); napis(i, bl - 0.0760, z, 0.0095, x=xf - 0.0016)
    if k != 'bieda':
        for i, z in ((WN.WIPER, -0.248), (WN.DIM if k == 'zwykla' else WN.HEATER, -0.215)): galka(c, xf, bl - 0.0650, z, gal, 0.0066)


def rekaw(c, s, xf, bl, hw, face, napis, ram):
    """prawa strona deski: schowek, uchwyt, radio, papiery i drobiazgi tych, którzy tym autem jeżdżą"""
    dod = s['dod']; robo = s['kon'] in ('blacha', 'bieda'); z0 = 0.200
    if s['uk'] == 'wyscig':
        c.lathe([(0.001, 0.034), (-0.0030, 0.0335), (-0.0036, 0.0003)], PAP, (xf, bl - 0.0620, 0.190), 'x', 40, out=-1); napis(WN.MARKA + s['marka'], bl - 0.0620, 0.190, 0.0270, xf - 0.0042)  # biały krąg startowy
    elif robo:  # bez schowka: tabliczka producenta
        plyta(c, xf - 0.0024, xf + 0.001, z0, bl - 0.0620, 0.0330, 0.0120, 0.002, ram); napis(WN.MARKA + s['marka'], bl - 0.0620, z0, 0.0290, xf - 0.0030); [sruba(c, xf - 0.0024, bl - 0.0620, z0 + d, 0.0014) for d in (-0.0305, 0.0305)]
    else:
        plyta(c, xf - 0.0032, xf + 0.001, z0, bl - 0.0660, 0.0760, 0.0330, 0.007, s['pas'] if s['pas'] != GIL else BLO); ramka(c, xf - 0.0028, z0, bl - 0.0660, 0.0760, 0.0330, 0.007, 0.0013, ram); napis(WN.MARKA + s['marka'], bl - 0.0520, z0, 0.0290, xf - 0.0038)
        c.lathe([(0.001, 0.0072), (-0.004, 0.0068), (-0.0055, 0.0050), (-0.0055, 0.0003)], ram, (xf - 0.003, bl - 0.0880, z0), 'x', 16, out=-1); c.box(xf - 0.0088, bl - 0.0905, z0 - 0.0004, xf - 0.0083, bl - 0.0855, z0 + 0.0004, CIE)
    if 'uchwyt' in dod: c.tube([(xf, bl - 0.022, 0.130), (xf - 0.018, bl - 0.021, 0.136), (xf - 0.020, bl - 0.021, 0.20), (xf - 0.018, bl - 0.021, 0.264), (xf, bl - 0.022, 0.270)], 0.0042, ram, 10); c.tube([(xf - 0.020, bl - 0.021, z) for z in (0.155, 0.17, 0.20, 0.23, 0.245)], [0.0045, 0.0062, 0.0064, 0.0062, 0.0045], KOS if s['gal'] == KOS else WNE, 12)
    if 'zapalniczka' in dod: c.lathe([(0.001, 0.0090), (-0.004, 0.0085), (-0.006, 0.0062)], CHR, (xf, bl - 0.0620, 0.104), 'x', 18, out=-1); c.lathe([(-0.004, 0.0058), (-0.011, 0.0056), (-0.0125, 0.0040), (-0.0125, 0.0003)], BLO, (xf, bl - 0.0620, 0.104), 'x', 18, out=-1)
    if 'krzyz' in dod: c.box(xf - 0.0032, bl - 0.0860, 0.1016, xf - 0.0010, bl - 0.0380, 0.1064, MOS); c.box(xf - 0.0032, bl - 0.0560, 0.0900, xf - 0.0010, bl - 0.0512, 0.1180, MOS)
    if 'radio' in dod:  # odbiornik pod konsolą: głośnik za żaluzją, skala i dwa pokrętła; wąski, żeby kolana miały miejsce
        y = bl - 0.142; dr = s['kon'] == 'luks'; plyta(c, xf - 0.006, xf + 0.050, 0.0, y, 0.0500, 0.0245, 0.010, DRE if dr else BAK); ramka(c, xf - 0.0052, 0.0, y, 0.0465, 0.0212, 0.008, 0.0012, MOS)
        for k in range(7): c.box(xf - 0.0072, y - 0.016 + k * 0.0052, -0.0375, xf - 0.0058, y - 0.0135 + k * 0.0052, -0.0045, MOS)
        plyta(c, xf - 0.0070, xf - 0.005, 0.0205, y + 0.0065, 0.0172, 0.0058, 0.003, PAP); napis(WN.RADIO, y + 0.0065, 0.0205, 0.0164, xf - 0.00715); c.box(xf - 0.0076, y + 0.0015, 0.0140, xf - 0.0071, y + 0.0115, 0.0148, CZE)
        for z in (0.0110, 0.0300): galka(c, xf - 0.006, y - 0.0110, z, KOS, 0.0054, 0.010, MOS)
    if 'odbiornik' in dod:  # policyjny odbiornik: jednokierunkowe radio na falach średnich, z głośnikiem i lampką
        y = bl - 0.142; q_ = xf + 0.018; plyta(c, q_ - 0.026, xf + 0.050, 0.0, y, 0.0520, 0.0250, 0.006, GUM); [c.lathe([(-0.0265, r), (-0.0280, r - 0.0012), (-0.0265, r - 0.0024)], CHR, (q_, y, -0.028), 'x', 24, out=-1) for r in (0.0195, 0.0145, 0.0095, 0.0045)]
        for z in (0.0030, 0.0200, 0.0370): galka(c, q_ - 0.026, y - 0.0100, z, BAK, 0.0058, 0.010)
        c.lathe([(-0.026, 0.0046), (-0.029, 0.0044), (-0.031, 0.0032), (-0.032, 0.0003)], CZE, (q_, y + 0.0115, 0.0420), 'x', 14, out=-1); plyta(c, q_ - 0.0275, q_ - 0.025, 0.0150, y + 0.0115, 0.0180, 0.0066, 0.003, PAP); napis(WN.RADIO + 1, y + 0.0115, 0.0150, 0.0168, q_ - 0.0277)
    if 'syrena' in dod: y = bl - 0.030; c.lathe([(0.001, 0.0095), (-0.005, 0.0090), (-0.0075, 0.0070)], CHR, (xf, y, 0.110), 'x', 20, out=-1); c.lathe([(-0.0060, 0.0072), (-0.0110, 0.0062), (-0.0135, 0.0036), (-0.0140, 0.0003)], CZE, (xf, y, 0.110), 'x', 18, out=-1)  # czerwona lampka syreny
    def papier(i, y, z, w, h, rot):  # kartka wpięta w sprężynę
        napis(WN.PAPIER + i, y, z, w, xf - 0.0036, rot); plyta(c, xf - 0.0062, xf - 0.0006, z, y + h, 0.0085, 0.0042, 0.0015, CHR); sruba(c, xf - 0.0062, y + h, z, 0.0016)
    if 'licencja' in dod: plyta(c, xf - 0.0030, xf + 0.001, 0.110, bl - 0.0620, 0.0190, 0.0260, 0.002, CHR); napis(WN.PAPIER + WN.LICENCJA, bl - 0.0620, 0.110, 0.0172, xf - 0.0036)
    if 'przewozowy' in dod: papier(WN.PRZEWOZ, bl - 0.0620, 0.112, 0.0230, 0.0300, 0.06)
    if 'zdjecie' in dod: papier(WN.ZDJECIE, bl - 0.0620, 0.116 if 'medal' not in dod else 0.132, 0.0185, 0.0220, -0.07)
    if 'mapa' in dod: papier(WN.MAPA, bl - 0.0620, 0.112, 0.0290, 0.0215, 0.03)
    if 'poszukiwany' in dod: papier(WN.LISTG, bl - 0.0620, 0.108, 0.0170, 0.0240, 0.04)
    if 'apteczka' in dod: x = xf + 0.030; y = bl - 0.142; plyta(c, x, xf + 0.064, 0.190, y, 0.0480, 0.0260, 0.004, PAP); c.box(x - 0.0008, y - 0.0140, 0.1860, x + 0.0005, y + 0.0140, 0.1940, CZE); c.box(x - 0.0008, y - 0.0040, 0.1760, x + 0.0005, y + 0.0040, 0.2040, CZE); [c.box(x - 0.0020, y + 0.0200, 0.190 + d - 0.005, x, y + 0.0265, 0.190 + d + 0.005, CHR) for d in (-0.034, 0.034)]


def drzwi(c, cab, s, bl, ram):
    """obicie drzwi: od gołej blachy z przetłoczeniem po pikowaną skórę pod drewnianą półką"""
    d0, d1, dy = cab.door[:3]; xa, xb, ya, yb = d0 + 0.020, d1 - 0.020, max(dy + 0.030, 0.262), bl - 0.128; typ = s['drzwi']
    for sd in (1, -1):
        c.part = 4 if sd > 0 else 3; w_ = lambda x, y, t=0.0165: (x, y, sd * (cab.z(y) - t))
        def plat(x0, x1_, y0, y1, f, slot, nx=13, ny=6): G = np.array([[w_(x, y, f(x, y)) for x in np.linspace(x0, x1_, nx)] for y in np.linspace(y0, y1, ny)]); g = np.cross(G[1:, :-1] - G[:-1, :-1], G[:-1, 1:] - G[:-1, :-1]); c.surf(G, slot, flip=g[..., 2].sum() * sd > 0)
        def rama_(x0, x1_, y0, y1, r, slot, t=0.0208): [c.tube([w_(x, y, t) for x in np.linspace(x0, x1_, 7)], r, slot, 6) for y in (y0, y1)]; [c.tube([w_(x, y, t) for y in np.linspace(y0, y1, 6)], r, slot, 6) for x in (x0, x1_)]
        kant = lambda x, y, a, b, u, v, m: np.clip(min(x - a, b - x) / m, 0, 1) * np.clip(min(y - u, v - y) / m, 0, 1)
        if typ in ('pik', 'luks'):  # pionowe wałki skóry w metalowej ramce
            np_ = max(4, int((xb - xa) / (0.030 if typ == 'pik' else 0.021))); plat(xa, xb, ya, yb, lambda x, y: 0.0150 + 0.0052 * abs(np.sin(np.pi * (x - xa) / (xb - xa) * np_)) ** 0.5, WNE, np_ * 6 + 1); rama_(xa, xb, ya, yb, 0.0026, ram)
            if typ == 'luks':  # drewniana listwa z mosiężną żyłką i popielniczka
                plat(xa - 0.012, xb + 0.012, bl - 0.034, bl - 0.010, lambda x, y: 0.0150 + 0.0050 * (1 - (2 * (y - bl + 0.022) / 0.024) ** 4), DRE, 15, 9); c.tube([w_(x, bl - 0.022, 0.0203) for x in np.linspace(xa, xb, 9)], 0.0010, MOS, 5); plyta_ = w_((xa + xb) / 2 + 0.050, bl - 0.052, 0.0205); c.box(plyta_[0] - 0.013, plyta_[1] - 0.008, min(plyta_[2], plyta_[2] + sd * 0.006), plyta_[0] + 0.013, plyta_[1] + 0.008, max(plyta_[2], plyta_[2] + sd * 0.006), ram)
        elif typ == 'sukno':  # gładkie sukno, u dołu dywanik, chromowana żyłka
            plat(xa, xb, ya + 0.045, yb, lambda x, y: 0.0142 + 0.0030 * kant(x, y, xa, xb, ya + 0.045, yb, 0.012), WNE, 25, 12); plat(xa, xb, ya, ya + 0.042, lambda x, y: 0.0155, GUM); c.tube([w_(x, ya + 0.0435, 0.0165) for x in np.linspace(xa, xb, 7)], 0.0020, ram, 6); c.tube([w_(x, yb + 0.004, 0.0160) for x in np.linspace(xa, xb, 7)], 0.0020, ram, 6)
        elif typ == 'derma':  # zmywalna derma z dwoma przeszyciami
            plat(xa, xb, ya, yb, lambda x, y: 0.0142 + 0.0024 * kant(x, y, xa, xb, ya, yb, 0.010) - 0.0016 * (min(abs(y - ya - 0.06), abs(y - yb + 0.05)) < 0.0035), WNE, 25, 33); [c.lathe([(0, 0.0028), (-sd * 0.0014, 0.0022), (-sd * 0.0020, 0.0003)], CHR, w_(x, y, 0.0160), 'z', 8, out=0) for x in (xa + 0.006, (xa + xb) / 2, xb - 0.006) for y in (ya + 0.006, yb - 0.006)]
        elif typ == 'blacha':  # tłoczona blacha i skórzany pas zamiast klamki do zamykania
            plat(xa, xb, ya, yb, lambda x, y: 0.0136 + 0.0050 * kant(x, y, xa, xb, ya, yb, 0.012) * (1 - 0.8 * kant(x, y, xa + 0.022, xb - 0.022, ya + 0.022, yb - 0.022, 0.010)), LAK, 41, 27); a, b = w_(xa + 0.06, bl - 0.100, 0.0175), w_(xb - 0.05, bl - 0.100, 0.0175); m = (np.array(a) + b) / 2 - [0, 0.012, sd * 0.012]
            t = np.linspace(0, 1, 13)[:, None]; L = np.array(a) * (1 - t) ** 2 + 2 * m * t * (1 - t) + np.array(b) * t ** 2; c.both(np.stack([L + [0, 0.0075, 0], L - [0, 0.0075, 0]]), BLO); [c.lathe([(0, 0.0040), (-sd * 0.0020, 0.0030), (-sd * 0.0026, 0.0003)], CHR, tuple(p), 'z', 10, out=0) for p in (a, b)]
        elif typ == 'tania':  # malowana blacha i cienki panel z tektury
            plat(xa, xb, ya, bl - 0.020, lambda x, y: 0.0136 + 0.0030 * kant(x, y, xa, xb, ya, bl - 0.020, 0.008), LAK, 21, 15); plat(xa + 0.012, xb - 0.012, ya + 0.012, yb, lambda x, y: 0.0172, WNE); [c.lathe([(0, 0.0026), (-sd * 0.0012, 0.0020), (-sd * 0.0016, 0.0003)], CHR, w_(x, y, 0.0172), 'z', 8, out=0) for x in (xa + 0.018, (xa + xb) / 2, xb - 0.018) for y in (ya + 0.018, yb - 0.006)]
        elif typ == 'drewno':  # pionowe deski w ramie
            n = max(4, int((xb - xa) / 0.036)); f = lambda x: abs(((x - xa) / (xb - xa) * n + 0.5) % 1 - 0.5); plat(xa, xb, ya, yb, lambda x, y: 0.0142 + 0.0030 * min(1.0, f(x) / 0.05), DRE, n * 20 + 1)
            [plat(xa - 0.008, xb + 0.008, y, y + 0.022, lambda x, y_: 0.0205, DRE) for y in (ya - 0.004, yb - 0.004)]
        elif typ == 'sport':  # skóra z naciągniętą kieszenią na mapy i blaszaną listwą
            plat(xa, xb, ya, yb, lambda x, y: 0.0142 + 0.0024 * kant(x, y, xa, xb, ya, yb, 0.010), WNE, 21, 9); h_ = ya + (yb - ya) * 0.62; plat(xa + 0.010, xb - 0.010, ya + 0.004, h_, lambda x, y: 0.0168 + 0.0085 * kant(x, y, xa + 0.010, xb - 0.010, ya + 0.004, h_ + 0.05, 0.045), WNE, 21, 9); c.tube([w_(x, h_, 0.0168 + 0.0085 * np.clip(min(x - xa - 0.010, xb - 0.010 - x) / 0.045, 0, 1)) for x in np.linspace(xa + 0.010, xb - 0.010, 21)], 0.0022, WNE, 8); plat(xa, xb, yb + 0.002, yb + 0.018, lambda x, y: 0.0160, GIL)
        else:  # 'deco': sukno i trzy chromowane strzały
            plat(xa, xb, ya, yb, lambda x, y: 0.0142 + 0.0030 * kant(x, y, xa, xb, ya, yb, 0.012), WNE, 25, 12)
            for k in range(3): y = yb - 0.016 - k * 0.013; c.tube([w_(x, y, 0.0175) for x in np.linspace(xb - 0.006, xa + 0.02 + k * 0.045, 9)], np.r_[np.full(8, 0.0020), 0.0006], CHR, 6)
        z = sd * (cab.z(bl - 0.075) - 0.015); x = xa + 0.012; c.lathe([(0, 0.0095), (-sd * 0.004, 0.0090), (-sd * 0.007, 0.0050)], ram, (x, bl - 0.075, z), 'z', 14, out=0); c.tube([(x, bl - 0.075, z - sd * 0.007), (x + 0.018, bl - 0.077, z - sd * 0.011), (x + 0.036, bl - 0.080, z - sd * 0.009)], [0.0040, 0.0034, 0.0026], ram, 8)
    c.part = 0


def dodatki(c, h, s, bl, hw, benches, up, zd):
    """szklana przegroda, firanki, wazonik, poręcz za kanapą, gaśnica"""
    cab, dod = h.cab, s['dod']
    if "wazonik" in dod and cab.wind:  # kryształowy wazonik z różą przy słupku pasażera
        y = bl + 0.075; x = cab.x1 - 0.020 - float(cab.hp(y)) * cab.lean - 0.030; z = min(cab.wind if cab.wind > 0.05 else 0.27, cab.hw - 0.05) - 0.016
        c.lathe([(-0.034, 0.0003), (-0.032, 0.0035), (-0.010, 0.0065), (0.012, 0.0105), (0.013, 0.0085)], SZK, (x, y, z), 'y', 16, out=0); c.lathe([(-0.002, 0.0098), (0.0, 0.0108), (0.002, 0.0100)], MOS, (x, y, z), 'y', 16); c.tube([(x, y, z), (x + 0.018, y - 0.002, z + 0.006)], 0.0020, MOS, 6); c.tube([(x, y + 0.004, z), (x - 0.003, y + 0.024, z - 0.002)], 0.0011, BLO, 5)
        for k in range(3): c.lathe([(-0.006, 0.0010), (0.0, 0.0075 - k * 0.0016), (0.007 - k * 0.001, 0.0070 - k * 0.0020)], CZE, (x - 0.003, y + 0.028 + k * 0.0015, z - 0.002), 'y', 9, out=0)
    if 'gasnica' in dod: x, y, z = cab.x1 - 0.135, 0.282, hw - 0.028; c.lathe([(0.0, 0.0003), (0.0, 0.0150), (0.004, 0.0175), (0.082, 0.0175), (0.092, 0.0120), (0.094, 0.0060), (0.104, 0.0060), (0.104, 0.0003)], MOS, (x, y, z), 'x', 20); [c.lathe([(k, 0.0186), (k + 0.007, 0.0186)], BLO, (x, y, z), 'x', 20) for k in (0.018, 0.062)]; c.tube([(x + 0.100, y, z), (x + 0.100, y + 0.016, z), (x + 0.088, y + 0.024, z)], 0.0022, BLO, 6)


def kokpit(c, h, s):
    """c: nowa siatka kokpitu, h: gotowe auto (kabina i trafianie w jego ścianki), s: styl"""
    import trimesh
    cab = h.cab; benches, up, xw, zd = h.kab; x1, bl, hw = cab.x1 - 0.013, cab.belt, cab.hw - 0.03; P, N, F, S = h.done(); ok = (S[F[:, 0]] % 16) != 3; m = trimesh.Trimesh(P, F[ok], process=False)
    def hit(o, d):
        l, r, _ = m.ray.intersects_location(np.array([o], float), np.array([d], float), multiple_hits=False); return l[0] if len(l) else None
    face = lambda y: np.interp(y, [bl - 0.105, bl - 0.040, bl - 0.012], [x1 - 0.0600, x1 - 0.0660, x1 - 0.0600]) - 0.0004  # lico deski na wysokości y
    c.zeg, c.etyk = [], []; dod = s['dod']; ram = s.get('ramki', CHR); puszka(c, h.desk[0], h.desk[1], zd, s); xf = face(bl - 0.06); napis = lambda i, y, z, w=0.0088, x=None, rot=0.0: c.etyk.append((i, (xf - 0.0046) if x is None else x, y, z, w, rot))
    # pas ozdobny na całą szerokość deski, z listwą
    ys = np.linspace(bl - 0.108, bl - 0.016, 9); zs = np.linspace(-hw + 0.006, hw - 0.006, 25); c.surf(np.array([[(face(y) - 0.0009, y, z) for z in zs] for y in ys[::-1]]), s['pas'], flip=False)
    if s['kon'] != 'blacha':
        for y in (bl - 0.109, bl - 0.0155): c.tube([(face(y) - 0.0012, y, z) for z in zs], 0.0019, ram, 6)
    else:  # tłoczona blacha: dwa podłużne przetłoczenia i nity na końcach
        for y in (bl - 0.030, bl - 0.096): c.tube([(face(y) + 0.0012, y, z) for z in np.linspace(-hw + 0.03, hw - 0.03, 25)], 0.0034, s['pas'], 8); [sruba(c, face(y) - 0.0012, y, z, 0.0026) for z in (-hw + 0.018, hw - 0.018)]
    if s['deska'] not in (LAK,): c.tube([(x1 - 0.052, bl - 0.0005, z) for z in zs], np.r_[0.004, np.full(23, 0.0085), 0.004], WNE, 10)  # skórzany wałek na krawędzi
    if 'smugi' in dod:  # chromowane smugi pędu przez całą deskę
        for k in range(4): y = bl - 0.034 - k * 0.0165; [c.tube([(face(y) - 0.0014, y, z) for z in np.linspace(a_, b_, 9)], np.r_[np.full(8, 0.0019), 0.0006] if sg > 0 else np.r_[0.0006, np.full(8, 0.0019)], CHR, 6) for a_, b_, sg in ((0.086, hw - 0.02 - k * 0.030, 1), (-hw + 0.02 + k * 0.012, -0.086, -1))]
    konsola(c, s, xf, bl, napis, ram); rekaw(c, s, xf, bl, hw, face, napis, ram)
    # listwa pod szybą, słupki i wycieraczka
    if cab.wind:
        fx = lambda y: cab.x1 - float(cab.hp(y)) * cab.lean - 0.0175; w = min(cab.wind if cab.wind > 0.05 else 0.27, cab.hw - 0.05); y0, y1 = bl + 0.014, cab.sh - 0.010; mat = s['ramy']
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
            Q = lambda k, t: mid + d * (o[:, 1:2] * k) + np.array([0, 0, 1.0]) * (o[:, :1] * k) + u * t; g0 = np.stack([Q(0.002, 0.004), Q(0.6, 0.004), Q(0.95, 0.0035), Q(1.0, 0.0), Q(0.95, -0.003)]); e = np.cross(g0[1, 0] - g0[0, 0], g0[0, 1] - g0[0, 0]); c.both(g0, TAP if s.get('sciany', TAP) == TAP else BLO)
            c.tube([q0 + [0, -0.002, z] for z in (-0.105, 0.0, 0.105)], 0.0022, CHR, 6)
        # ożebrowanie podsufitki i lampka w suficie
        for xr in np.linspace(cab.x1 - 0.17, max(cab.x0 + 0.16, cab.x1 - 0.75), 4):
            p = [hit((xr, cab.sh, z), (0, 1, 0)) for z in np.linspace(-cab.hw + 0.10, cab.hw - 0.10, 13)]
            if all(v is not None for v in p): c.tube([v - [0, 0.0012, 0] for v in p], 0.0022 if s.get('sciany', TAP) == TAP else 0.0042, s.get('sciany', TAP), 5)
        r = hit((cab.x1 - 0.36, cab.sh, 0.0), (0, 1, 0))
        if r is not None and s['kon'] not in ('bieda',): c.lathe([(0.0, 0.030), (-0.004, 0.029), (-0.007, 0.025)], CHR, tuple(r), 'y', 24); c.lathe([(-0.005, 0.0255), (-0.012, 0.0215), (-0.017, 0.012), (-0.0185, 0.0003)], SZK, tuple(r), 'y', 20)
    if cab.door and s['drzwi']: drzwi(c, cab, s, bl, ram)
    dodatki(c, h, s, bl, hw, benches, up, zd)
    # lusterko: sama ramka i ramię, obrócone do oczu kierowcy; taflę z odbiciem rysuje gra
    x, y, z, hz, hy, nx, ny, nz = lustro(cab, h.kab, h.bio); n = np.array([nx, ny, nz]); u = np.cross(-n, [0, 1.0, 0]); u /= np.linalg.norm(u); v = np.cross(n, u); o = np.array([x, y, z]); e = o - n * 0.008; top = np.array([x + 0.030, y + hy + 0.022, z]) if cab.wind else np.array([x + 0.010, y - 0.055, z])
    c.tube([e, (e + top) / 2 + [0.004, 0, 0], top], 0.0032, CHR, 8); c.lathe([(-0.005, 0.0003), (-0.004, 0.0048), (0.0, 0.0060), (0.004, 0.0048), (0.005, 0.0003)], CHR, tuple(e), 'x', 12); n0 = len(c.P)
    plyta(c, 0.0005, 0.0090, 0.0, 0.0, hz + 0.0040, hy + 0.0040, 0.0125, BLO, back=True); ramka(c, 0.0004, 0.0, 0.0, hz + 0.0026, hy + 0.0026, 0.0115, 0.0024, CHR, 8); M = np.stack([-n, v, u])
    for q in range(n0, len(c.P)): c.P[q] = c.P[q] @ M + o; c.N[q] = c.N[q] @ M
    if 'taks' in dod:  # taksometr: skrzynka na desce, chorągiewka „FOR HIRE” w dół i okienko opłaty (cyfry kładzie gra)
        y = bl + 0.036; xt_ = xf + 0.012; plyta(c, xt_ - 0.004, xt_ + 0.045, 0.135, y, 0.0440, 0.0300, 0.006, BLO, back=True); ramka(c, xt_ - 0.0036, 0.135, y, 0.0440, 0.0300, 0.006, 0.0014, CHR); plyta(c, xt_ - 0.0050, xt_ - 0.003, 0.135, y + 0.006, 0.0300, 0.0100, 0.002, CIE); ramka(c, xt_ - 0.0050, 0.135, y + 0.006, 0.0300, 0.0100, 0.002, 0.0010, MOS)
        c.tube([(xt_ + 0.020, y + 0.022, 0.180), (xt_ + 0.020, y + 0.022, 0.194)], 0.0040, CHR, 8); c.tube([(xt_ + 0.020, y + 0.022, 0.192), (xt_ - 0.002, y - 0.004, 0.194)], 0.0022, CHR, 6); plyta(c, xt_ - 0.022, xt_ - 0.020, 0.194, y - 0.014, 0.0190, 0.0110, 0.003, CZE, back=True); napis(WN.TAKS, bl + 0.0420, 0.135, 0.0150, xf + 0.0066); napis(WN.FARE, bl + 0.0225, 0.135, 0.0110, xf + 0.0077)
    if 'medal' in dod: c.lathe([(0.0008, 0.0100), (-0.0012, 0.0100), (-0.0018, 0.0090), (-0.0012, 0.0080), (-0.0012, 0.0003)], MOS, (xf - 0.0015, bl - 0.0400, 0.0930), 'x', 24, out=-1); c.lathe([(-0.0012, 0.0062), (-0.0022, 0.0040), (-0.0026, 0.0003)], MOS, (xf - 0.0015, bl - 0.0410, 0.0930), 'x', 16, out=-1)  # medalik świętego Krzysztofa
    c.kok = (xf, bl)
    # kolumna kierownicy: mosiężny kołnierz i dźwigienki zapłonu i gazu ręcznego
    ys = bl - 0.005 + (0.0 if cab.wind else 0.020); q = np.array([h.kier[0] + 0.004, h.kier[1], zd]); e = np.array([x1 - 0.002, ys - 0.082, zd]); d = (e - q) / np.linalg.norm(e - q); c.tube([q + d * t for t in (0.012, 0.020, 0.034, 0.040)], [0.0105, 0.0125, 0.0125, 0.0100], CHR, 14); c.tube([q + d * t for t in (0.040, 0.085)], 0.0098, BLO, 14)
    for sd, a in ((-1, 0.030), (1, 0.030)): t = q + d * a; c.tube([t, t + [-0.004, 0.006, sd * 0.030], t + [-0.006, 0.007, sd * 0.040]], [0.0022, 0.0020, 0.0018], CHR, 6); c.lathe([(-0.004, 0.0003), (-0.003, 0.0042), (0.0, 0.0052), (0.003, 0.0042), (0.004, 0.0003)], s['gal'], tuple(t + [-0.006, 0.007, sd * 0.043]), 'z', 10)
    # podłoga: guma z żeberkami, pedały, lewarek z gałką i hamulec ręczny
    fl = 0.246; xt = x1 - 0.045
    pod = s.get('podloga', 'guma'); xa, xb = xw - 0.12, x1 + 0.008
    if pod == 'guma': [c.box(xa, fl, z - 0.0016, xb, fl + 0.0018, z + 0.0016, GUM) for z in np.linspace(-hw + 0.03, hw - 0.03, 22)]
    elif pod == 'deski': n = 9; w = 2 * (hw - 0.012) / n; [c.box(xa, fl, -hw + 0.012 + w * k + 0.0012, xb, fl + 0.0022, -hw + 0.012 + w * (k + 1) - 0.0012, DRE) for k in range(n)]; c.box(xb - 0.10, fl + 0.0022, zd - 0.075, xb, fl + 0.0040, zd + 0.085, GUM)
    elif pod == 'dywan': c.box(xa, fl, -hw + 0.012, xb, fl + 0.0030, hw - 0.012, TAP); c.box(xb - 0.115, fl + 0.0030, zd - 0.062, xb - 0.030, fl + 0.0045, zd + 0.080, GUM); [c.tube([(xa + 0.004, fl + 0.003, z), (xb - 0.004, fl + 0.003, z)], 0.0022, WNE, 6) for z in (-hw + 0.014, hw - 0.014)]
    else: c.box(xa, fl, -hw + 0.012, xb, fl + 0.0020, hw - 0.012, GIL); [c.box(xa, fl + 0.002, z - 0.0012, xb, fl + 0.0032, z + 0.0012, CHR) for z in np.linspace(-hw + 0.06, hw - 0.06, 9)]
    # pedały w głębi wnęki, równolegle do pochyłej podłogi: stopy kierowcy leżą na nich, a nie w nich
    xs, tg, nx, ny = cab.x1 - 0.008, 0.70, -0.573, 0.819; P_ = lambda u, h: (xs + u + nx * h, fl + u * tg + ny * h)  # u: w głąb, h: nad pochyłością
    for z in (-0.050, 0.006): x_, y_ = P_(0.076, 0.0045); pedal(c, x_, y_, zd + z, 0.0150, 0.0145, a=0.96); g_ = P_(0.080, -0.012); c.tube([(x_ + 0.004, y_ - 0.002, zd + z), (*g_, zd + z)], 0.0036, CHR, 8)
    x_, y_ = P_(0.066, 0.0040); pedal(c, x_, y_, zd + 0.056, 0.0270, 0.0115, a=0.96)
    # lewarek i hamulec stoją w wolnym pasie między kolanami kierowcy i pasażera
    p = [(xw - 0.015, fl, 0.000), (xw - 0.032, 0.335, -0.002), (xw - 0.066, 0.405, -0.005), (xw - 0.078, 0.432, -0.006)]; c.tube(np.array(p), [0.0052, 0.0046, 0.0042, 0.0040], CHR, 10); c.lathe([(-0.014, 0.0003), (-0.012, 0.0075), (-0.004, 0.0118), (0.004, 0.0124), (0.011, 0.0094), (0.0145, 0.0040), (0.015, 0.0003)], KOS if s['gal'] == KOS else BLO, (xw - 0.080, 0.444, -0.006), 'y', 18)
    c.lathe([(0, 0.030), (0.006, 0.029), (0.012, 0.022), (0.018, 0.021), (0.024, 0.014), (0.030, 0.013), (0.036, 0.007), (0.038, 0.0055)], GUM, (xw - 0.015, fl, 0.002), 'y', 18)
    c.tube([(xw + 0.010, fl, 0.0175), (xw - 0.046, 0.355, 0.0175)], 0.0040, CHR, 8); c.tube([(xw - 0.046, 0.355, 0.0175), (xw - 0.068, 0.392, 0.0175)], [0.0054, 0.0060], BLO, 10); c.lathe([(0, 0.0036), (0.005, 0.0032), (0.006, 0.0003)], CHR, (xw - 0.0685, 0.393, 0.0175), 'y', 10)
    c.extra = (P, F[ok])


def lustro(cab, kab, bio):
    """tafla lusterka: środek x, y, z, pół szerokości i wysokości, normalna: dwusieczna między okiem kierowcy a widokiem za autem"""
    x, y, hz, hy = (cab.x1 - 0.013 - 0.040, cab.sh - 0.036, 0.0560, 0.0135) if cab.wind else (cab.x1 - 0.013 - 0.055, cab.belt + getattr(cab, 'lust', 0.200), 0.0500, 0.0120); c = np.array([x, y, 0.0]); e = np.array([kab[0] + 0.115, bio + 0.300, kab[3]]) - c; r = np.array([-3.0, -0.10, 0.0])
    n = e / np.linalg.norm(e) + r / np.linalg.norm(r); n /= np.linalg.norm(n); return (x, y, 0.0, hz, hy, *n)
