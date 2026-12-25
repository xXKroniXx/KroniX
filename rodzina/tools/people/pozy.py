"""Ruchy układane ręcznie (kluczowe pozy + kinematyka odwrotna), dla czynności, których nie ma w nagraniach.

Klucz: (czas, {parametry}); parametr raz podany trwa do następnej zmiany, przejścia są łagodne.
  pel (x, y, z) przesunięcie miednicy, pr sp ch nk hd (rx, ry, rz) obroty w stopniach: miednica, plecy, klatka, szyja, głowa
  hl hr nadgarstek w układzie postaci (None = zwisa), el er kierunek łokcia, fl fr (kierunek palców), nl nr (kierunek wnętrza dłoni)
  sl sr stopa (x, z, obrót na zewnątrz, uniesienie, pochylenie palców w dół), kl kr kierunek kolana
Układ: +z przód, +x lewa strona postaci, +y góra; człowiek ma 0,917 jednostki."""
import numpy as np
import mocap as m
from mocap import *

REST = dict(pel=(0, 0, 0), pr=(0, 0, 0), sp=(0, 0, 0), ch=(0, 0, 0), nk=(0, 0, 0), hd=(0, 0, 0), hl=None, hr=None, el=(0.5, -0.3, -1), er=(-0.5, -0.3, -1),
            fl=None, fr=None, nl=None, nr=None, sl=(0.066, 0.015, 8, 0, 0), sr=(-0.066, -0.015, 8, 0, 0), kl=(0.12, 0, 1), kr=(-0.12, 0, 1))
CL = {}


def P(kind, name, *keys, breath=1.0, **o): CL[name] = (kind, keys, breath, o)


HANG_L, HANG_R = (0.135, 0.475, 0.045), (-0.135, 0.475, 0.045)
UPL = dict(hl=(0.195, 0.90, 0.055), hr=(-0.195, 0.90, 0.055), el=(1, -0.5, 0.1), er=(-1, -0.5, 0.1), fl=(0.1, 1, 0), fr=(-0.1, 1, 0), nl=(0, 0, 1), nr=(0, 0, 1))
CROSS = dict(hl=(-0.050, 0.640, 0.098), hr=(0.062, 0.606, 0.088), el=(1, -0.35, 0.3), er=(-1, -0.35, 0.3), fl=(-1, 0.25, -0.15), fr=(1, 0.1, -0.1), nl=(0, -0.2, -1), nr=(0, -0.2, -1))

# --- poddanie się
P('O', 'hands_up_in', (0, {}), (0.12, dict(sp=(-4, 0, 0))), (0.55, dict(UPL, sp=(-3, 0, 0), hd=(3, 0, 0), sl=(0.075, -0.02, 10, 0, 0))), (0.8, {}))
P('L', 'hands_up', (0, dict(UPL, sp=(-3, 0, 0), sl=(0.075, -0.02, 10, 0, 0))), (1.6, dict(hl=(0.188, 0.888, 0.06), hr=(-0.2, 0.905, 0.05), hd=(0, 9, 0))), (3.1, dict(hd=(4, -8, 0), hl=(0.198, 0.905, 0.05), hr=(-0.186, 0.89, 0.06))), (4.4, dict(UPL, hd=(0, 0, 0))), breath=2.2)
KN = dict(pel=(0, -0.236, 0.02), sl=(0.07, -0.19, 4, 0.012, 78), sr=(-0.07, -0.19, 4, 0.012, 78), kl=(0.05, -0.25, 1), kr=(-0.05, -0.25, 1))
P('O', 'kneel_in', (0, dict(UPL)), (0.5, dict(pel=(0, -0.1, 0.0), sp=(12, 0, 0), sr=(-0.07, -0.17, 4, 0.05, 60))), (1.0, dict(KN, sp=(4, 0, 0))), (1.5, dict(hl=(0.07, 0.655, -0.05), hr=(-0.07, 0.655, -0.05), el=(1, 0.1, 0.05), er=(-1, 0.1, 0.05), fl=(-1, 0.1, 0), fr=(1, 0.1, 0), nl=(0, 0, 1), nr=(0, 0, 1), hd=(8, 0, 0))))
P('L', 'kneel', (0, dict(KN, sp=(4, 0, 0), hd=(8, 0, 0), hl=(0.07, 0.655, -0.05), hr=(-0.07, 0.655, -0.05), el=(1, 0.1, 0.05), er=(-1, 0.1, 0.05), fl=(-1, 0.1, 0), fr=(1, 0.1, 0), nl=(0, 0, 1), nr=(0, 0, 1))), (2, dict(hd=(12, 10, 0))), (4, dict(hd=(8, 0, 0))), breath=2)
P('L', 'cower', (0, dict(pel=(0, -0.17, -0.04), sp=(26, 0, 0), ch=(20, 0, 0), nk=(12, 0, 0), hd=(14, 0, 0), hl=(0.075, 0.70, 0.19), hr=(-0.075, 0.70, 0.19), el=(1, -0.5, 0.6), er=(-1, -0.5, 0.6), fl=(-0.5, 0.6, -0.8), fr=(0.5, 0.6, -0.8), nl=(-0.3, -1, -0.4), nr=(0.3, -1, -0.4), sl=(0.08, 0.04, 14, 0, 0), sr=(-0.08, -0.05, 14, 0.0, 12))), (0.35, dict(pel=(0.004, -0.176, -0.04))), (0.7, dict(pel=(-0.003, -0.168, -0.04))), (1.1, dict(pel=(0, -0.17, -0.04))), breath=4)

# --- postawa
LW = dict(CROSS, pel=(0, -0.012, -0.045), pr=(-3, 0, 0), sp=(-5, 0, 0), nk=(6, 0, 0), hd=(4, 0, 0), sl=(0.06, 0.075, 12, 0, 0), sr=(-0.055, -0.105, 5, 0.185, 38), kr=(-0.1, 0.1, 1))
P('L', 'lean_wall', (0, LW), (3, dict(hd=(2, 26, 0), nk=(4, 14, 0))), (5.6, dict(hd=(3, 22, 0))), (7.4, dict(hd=(6, -20, 0), nk=(5, -10, 0))), (10, dict(hd=(9, -4, 0), nk=(6, 0, 0))), (12, LW))
P('L', 'arms_cross', (0, dict(CROSS, sl=(0.075, 0.02, 12, 0, 0), sr=(-0.075, -0.02, 14, 0, 0))), (2.5, dict(pel=(0.016, -0.003, 0), hd=(0, 18, 0), pr=(0, 3, -1.5))), (5.5, dict(hd=(2, 12, 0))), (7.5, dict(pel=(-0.014, -0.003, 0), hd=(2, -16, 0), pr=(0, -3, 1.5))), (10, dict(pel=(0, 0, 0), hd=(0, 0, 0), pr=(0, 0, 0))))
PK = dict(hl=(0.112, 0.488, 0.050), hr=(-0.112, 0.488, 0.050), el=(1, 0, -0.9), er=(-1, 0, -0.9), fl=(-0.15, -1, 0.25), fr=(0.15, -1, 0.25), nl=(-1, 0, 0), nr=(1, 0, 0))
P('L', 'pockets', (0, PK), (2.4, dict(pel=(0.018, -0.004, 0), pr=(0, 4, -2), hd=(0, 14, 2))), (5, dict(hd=(-4, 20, 0))), (7, dict(pel=(-0.016, -0.004, 0), pr=(0, -4, 2), hd=(3, -14, 0))), (9.6, dict(pel=(0, 0, 0), pr=(0, 0, 0), hd=(0, 0, 0))))
HB = dict(hl=(0.018, 0.510, -0.088), hr=(-0.022, 0.498, -0.098), el=(1, 0.1, -0.5), er=(-1, 0.1, -0.5), fl=(-0.75, -0.6, 0), fr=(0.75, -0.6, 0), nl=(0.1, 0.1, -1), nr=(0.1, 0.1, -1), sp=(-3, 0, 0), sl=(0.08, 0.0, 14, 0, 0), sr=(-0.08, 0.0, 14, 0, 0))
P('L', 'hands_back', (0, HB), (2.6, dict(hd=(0, 24, 0), nk=(0, 10, 0))), (5, dict(hd=(0, 20, 0))), (6.4, dict(hd=(0, -24, 0), nk=(0, -10, 0), pel=(0, 0.006, 0.006))), (9, dict(hd=(0, -18, 0), pel=(0, 0, 0))), (10.4, dict(hd=(0, 0, 0), nk=(0, 0, 0))))
P('L', 'chin_think', (0, dict(hl=(-0.045, 0.60, 0.092), el=(1, -0.3, 0.4), fl=(-1, 0.1, 0), nl=(0, 0.6, -1), hr=(0.0, 0.745, 0.105), er=(-0.5, -1, 0.2), fr=(0.2, 1, -0.1), nr=(0.2, 0.1, -1), hd=(10, 0, 0))), (3, dict(hd=(6, 14, 4))), (6, dict(hd=(12, -6, 0))), (8, dict(hd=(10, 0, 0))))
P('L', 'lean_rail', (0, dict(pel=(0, -0.02, -0.06), pr=(12, 0, 0), sp=(18, 0, 0), ch=(8, 0, 0), nk=(-12, 0, 0), hd=(-10, 0, 0), hl=(0.035, 0.555, 0.20), hr=(-0.035, 0.560, 0.20), el=(1, -0.5, 0), er=(-1, -0.5, 0), fl=(-0.7, -0.3, 0.6), fr=(0.7, -0.3, 0.6), nl=(-0.3, -1, 0), nr=(0.3, -1, 0), sl=(0.07, 0.02, 8, 0, 0), sr=(-0.06, -0.09, 6, 0, 0))), (3, dict(hd=(-8, 18, 0))), (6, dict(hd=(-4, -16, 0))), (8.5, dict(hd=(-10, 0, 0))))
P('L', 'sit_ground', (0, dict(pel=(0, -0.425, -0.05), pr=(-8, 0, 0), sp=(16, 0, 0), ch=(10, 0, 0), nk=(4, 0, 0), hd=(2, 0, 0), sl=(0.11, 0.20, 20, 0, 0), sr=(-0.10, 0.23, 14, 0, 0), kl=(0.35, 1, 0.3), kr=(-0.35, 1, 0.3), hl=(0.10, 0.245, 0.13), el=(1, 0, 0), fl=(-0.3, -0.4, 1), nl=(0, -1, 0), hr=(-0.085, 0.30, 0.20), er=(-1, -0.4, 0), fr=(0.1, 0.15, 1), nr=(0.2, 1, 0))), (2.2, dict(hr=(-0.07, 0.315, 0.215), hd=(-10, 12, 0))), (3.6, dict(hr=(-0.07, 0.30, 0.21), hd=(-8, 16, 0))), (6, dict(hd=(10, -4, 0), hr=(-0.085, 0.295, 0.195))), (8, dict(hd=(2, 0, 0), hr=(-0.085, 0.30, 0.20))))

# --- gazeta, parasol, drobiazgi
RP = dict(hl=(0.098, 0.655, 0.155), hr=(-0.098, 0.655, 0.155), el=(1, -1, -0.1), er=(-1, -1, -0.1), fl=(-0.1, 0.8, 0.5), fr=(0.1, 0.8, 0.5), nl=(-1, 0, 0.1), nr=(1, 0, 0.1), nk=(8, 0, 0), hd=(14, 0, 0))
P('L', 'read_paper', (0, RP), (2.5, dict(hd=(12, 10, 0))), (4.8, dict(hd=(17, -8, 0))), (6.2, dict(hd=(12, 6, 0))), (7, dict(hr=(-0.02, 0.665, 0.165))), (7.7, dict(hr=(0.05, 0.665, 0.14))), (8.5, RP), (11, dict(hd=(16, -6, 0))), (13, RP), up=1)
P('L', 'umbrella', (0, dict(hr=(-0.075, 0.665, 0.120), er=(-1, -1, -0.2), fr=(0.8, 0.1, 0.55), nr=(0.55, 0, -0.8))), (1.5, dict(hr=(-0.077, 0.660, 0.122))), (3, dict(hr=(-0.075, 0.665, 0.120))), up=1, breath=0.4)
P('O', 'tip_hat', (0, {}), (0.45, dict(hr=(-0.060, 0.905, 0.125), er=(-1, -0.4, 0.3), fr=(0.35, 0.9, -0.1), nr=(0.7, 0, -0.7))), (0.75, dict(hr=(-0.058, 0.925, 0.135), hd=(12, 0, 0), sp=(5, 0, 0))), (1.05, dict(hr=(-0.060, 0.905, 0.125), hd=(3, 0, 0), sp=(0, 0, 0))), (1.6, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), hd=(0, 0, 0))), up=1)
P('O', 'salute', (0, {}), (0.35, dict(hr=(-0.115, 0.855, 0.075), er=(-1, -0.15, 0.1), fr=(0.75, 0.6, 0.02), nr=(0.3, -0.45, -0.75), sp=(-3, 0, 0))), (1.0, {}), (1.4, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), sp=(0, 0, 0))), up=1)
P('O', 'point', (0, {}), (0.4, dict(hr=(-0.110, 0.750, 0.262), er=(-1, -1, 0), fr=(0, 0.05, 1), nr=(0.3, -1, 0), ch=(0, 8, 0))), (1.4, dict(hr=(-0.112, 0.742, 0.262))), (1.9, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), ch=(0, 0, 0))), up=1)
P('O', 'check_watch', (0, {}), (0.55, dict(hl=(0.015, 0.650, 0.150), el=(1, -0.6, 0.1), fl=(-1, 0.05, 0.1), nl=(0, -0.8, -0.6), nk=(8, 0, 0), hd=(16, 6, 0))), (1.7, dict(hl=(0.015, 0.655, 0.148))), (2.3, dict(hl=HANG_L, el=(0.5, -0.3, -1), fl=(0, -1, 0.1), nl=(-1, 0, 0), nk=(0, 0, 0), hd=(0, 0, 0))), up=1)
P('O', 'light_cig', (0, {}), (0.6, dict(hr=(-0.030, 0.800, 0.130), er=(-1, -0.8, 0), fr=(0.4, 0.9, -0.2), nr=(0.8, 0, -0.6), hl=(0.035, 0.790, 0.135), el=(1, -0.8, 0), fl=(-0.4, 0.9, -0.2), nl=(-0.8, 0, -0.6), hd=(9, 0, 0))), (1.6, dict(hd=(12, 0, 3))), (2.1, dict(hl=HANG_L, el=(0.5, -0.3, -1), fl=(0, -1, 0.1), nl=(-1, 0, 0), hd=(-6, 0, 0))), (2.7, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), hd=(0, 0, 0))), up=1)
P('L', 'sell_paper', (0, dict(hl=(0.095, 0.600, 0.115), el=(1, -0.6, -0.6), fl=(-0.6, 0.1, 0.8), nl=(-0.3, 1, 0), hr=(-0.140, 0.965, 0.060), er=(-1, -0.2, 0.4), fr=(0.05, 1, 0.1), nr=(0.3, 0, 1), hd=(-6, 0, 0))), (0.5, dict(hr=(-0.175, 0.950, 0.055))), (1.0, dict(hr=(-0.120, 0.968, 0.065), hd=(-6, 18, 0))), (1.5, dict(hr=(-0.172, 0.952, 0.055))), (2.0, dict(hr=(-0.125, 0.966, 0.064), hd=(-6, 24, 0))), (3.2, dict(hr=(-0.110, 0.700, 0.165), er=(-1, -1, 0), hd=(0, 10, 0))), (4.8, dict(hr=(-0.105, 0.705, 0.170), hd=(2, -20, 0))), (5.6, dict(hr=(-0.140, 0.965, 0.060), er=(-1, -0.2, 0.4), hd=(-6, -14, 0))), (6.1, dict(hr=(-0.175, 0.950, 0.055))), (6.6, dict(hr=(-0.140, 0.965, 0.060), hd=(-6, 0, 0))))
P('L', 'shine_shoes', (0, dict(pel=(0, -0.235, -0.03), sp=(24, 0, 0), ch=(14, 0, 0), nk=(-4, 0, 0), hd=(12, 0, 0), sl=(0.08, 0.13, 6, 0, 0), sr=(-0.06, -0.20, 4, 0.012, 76), kr=(-0.05, -0.25, 1), hl=(0.075, 0.235, 0.245), hr=(-0.055, 0.245, 0.225), el=(1, 0.2, -0.3), er=(-1, 0.2, -0.3), fl=(-0.4, -0.5, 1), fr=(0.4, -0.5, 1), nl=(-1, -0.4, 0), nr=(1, -0.4, 0))), (0.28, dict(hl=(0.045, 0.245, 0.225), hr=(-0.085, 0.235, 0.245))), (0.56, dict(hl=(0.075, 0.235, 0.245), hr=(-0.055, 0.245, 0.225))), breath=0.6)
P('L', 'dice', (0, dict(pel=(0, -0.265, -0.07), sp=(26, 0, 0), ch=(12, 0, 0), nk=(-10, 0, 0), hd=(-4, 0, 0), sl=(0.09, 0.05, 20, 0, 0), sr=(-0.09, -0.02, 20, 0.0, 14), kl=(0.5, 0.2, 1), kr=(-0.5, 0.2, 1), hl=(0.11, 0.33, 0.14), el=(1, 0, 0), fl=(-0.4, -0.6, 0.6), nl=(-0.4, -1, 0), hr=(-0.105, 0.50, 0.16), er=(-1, -0.6, 0), fr=(0.1, 0.6, 0.8), nr=(0.6, 0.3, 0))), *[(0.15 * i, dict(hr=(-0.105 + 0.016 * (i % 2), 0.50 + 0.012 * (i % 3), 0.16))) for i in range(1, 9)], (1.5, dict(hr=(-0.09, 0.27, 0.27), fr=(0.1, -0.3, 1), nr=(0.2, -1, 0), sp=(32, 0, 0), hd=(6, 0, 0))), (2.6, dict(hr=(-0.10, 0.33, 0.18), sp=(24, 0, 0), hd=(8, -10, 0))), (4.2, dict(hr=(-0.10, 0.34, 0.17), hd=(-10, 22, 0))), (5.6, dict(hr=(-0.09, 0.20, 0.24), sp=(33, 0, 0), hd=(8, 0, 0))), (6.6, dict(hr=(-0.105, 0.50, 0.16), fr=(0.1, 0.6, 0.8), nr=(0.6, 0.3, 0), sp=(26, 0, 0), hd=(-4, 0, 0))))
P('L', 'cards', (0, dict(hl=(0.045, 0.640, 0.150), el=(1, -0.8, 0), fl=(-0.5, 0.75, 0.3), nl=(-0.4, 0, -1), hr=(-0.085, 0.595, 0.175), er=(-1, -0.8, 0), fr=(0.4, 0.1, 0.9), nr=(0.2, -1, 0), nk=(4, 0, 0), hd=(8, 6, 0))), (2.2, dict(hd=(6, -10, 0))), (3.2, dict(hr=(0.0, 0.660, 0.160), fr=(0.5, 0.7, 0.2), nr=(0.4, 0, -1), hd=(12, 8, 0))), (3.9, dict(hr=(-0.05, 0.575, 0.245), fr=(0.2, -0.1, 1), nr=(0.2, -1, 0))), (4.8, dict(hr=(-0.085, 0.595, 0.175), fr=(0.4, 0.1, 0.9), hd=(0, 16, 0))), (6.4, dict(hd=(2, -16, 0))), (8, dict(hd=(8, 6, 0))), up=1)
P('L', 'pray', (0, dict(hl=(0.012, 0.690, 0.120), hr=(-0.012, 0.690, 0.120), el=(1, -0.8, 0), er=(-1, -0.8, 0), fl=(-0.05, 1, 0.25), fr=(0.05, 1, 0.25), nl=(-1, 0, 0), nr=(1, 0, 0), nk=(12, 0, 0), hd=(16, 0, 0))), (4, dict(hd=(19, 0, 0))), (8, dict(hd=(16, 0, 0))), up=1)
P('O', 'cross_self', (0, {}), (0.45, dict(hr=(-0.015, 0.885, 0.105), er=(-1, -0.6, 0), fr=(0.2, 0.9, -0.3), nr=(0.2, 0, -1), hd=(8, 0, 0))), (0.85, dict(hr=(-0.012, 0.640, 0.115), fr=(0.8, 0.2, 0))), (1.2, dict(hr=(0.055, 0.735, 0.110))), (1.6, dict(hr=(-0.085, 0.735, 0.115), fr=(0.3, 0.8, -0.4))), (2.2, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), hd=(0, 0, 0))), up=1)
P('O', 'knock', (0, {}), (0.4, dict(hr=(-0.055, 0.735, 0.165), er=(-1, -0.7, 0), fr=(0.05, 0.4, 0.9), nr=(0.2, -0.9, 0.3))), *[(0.4 + 0.13 * i, dict(hr=(-0.055, 0.735, 0.165 + 0.035 * (i % 2)))) for i in range(1, 7)], (1.7, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0))), up=1)
P('O', 'door_push', (0, {}), (0.3, dict(hr=(-0.075, 0.590, 0.205), er=(-1, -0.6, -0.2), fr=(0.1, 0.2, 1), nr=(0.6, -0.8, 0))), (0.75, dict(hr=(-0.100, 0.600, 0.245), ch=(4, 8, 0))), (1.15, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), ch=(0, 0, 0))), up=1)

# --- auta: postać stoi twarzą do boku auta, klamka na wysokości 0,50 z przodu
P('O', 'car_open', (0, {}), (0.30, dict(hr=(-0.055, 0.505, 0.215), er=(-1, -0.4, -0.3), fr=(0.2, -0.1, 1), nr=(0.7, 0.2, -0.3), sp=(7, 0, 0), hd=(10, -6, 0))), (0.45, {}), (0.85, dict(hr=(-0.215, 0.520, 0.060), fr=(0.5, -0.1, 0.9), pel=(0.015, -0.008, -0.03), sp=(2, -10, 0), sr=(-0.075, -0.075, 12, 0, 0))), (1.05, dict(hr=(-0.225, 0.52, 0.03))), (1.3, dict(hr=HANG_R, fr=(0, -1, 0.1), nr=(1, 0, 0), pel=(0, 0, 0), sp=(0, 0, 0), hd=(0, 0, 0))))
P('O', 'car_close', (0, {}), (0.25, dict(hr=(-0.205, 0.560, 0.10), er=(-1, -0.4, -0.3), fr=(0.1, 0.4, 1), nr=(0.2, 0, 1), sp=(0, -8, 0))), (0.55, dict(hr=(-0.050, 0.560, 0.250), sp=(6, 10, 0), pel=(0, -0.004, 0.02))), (0.7, {}), (1.05, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), sp=(0, 0, 0), pel=(0, 0, 0))))
PICK = dict(pel=(0, -0.105, -0.05), sp=(20, 0, 0), ch=(8, 0, 0), nk=(-6, 0, 0), hd=(8, 0, 0), sl=(0.085, 0.055, 12, 0, 0), sr=(-0.075, -0.075, 10, 0, 10), hl=(0.030, 0.505, 0.215), hr=(-0.045, 0.500, 0.205), el=(1, -0.6, 0), er=(-1, -0.6, 0), fl=(-0.35, 0.1, 1), fr=(0.35, 0.0, 1), nl=(-1, 0, -0.2), nr=(1, 0, -0.2))
P('L', 'car_pick', (0, PICK), (0.35, dict(hr=(-0.040, 0.508, 0.210))), (0.6, dict(hr=(-0.048, 0.496, 0.207), hl=(0.032, 0.500, 0.218))), (1.0, dict(hr=(-0.041, 0.503, 0.212))), (1.4, dict(hd=(-4, 34, 0), nk=(-6, 16, 0))), (2.1, dict(hd=(-4, 38, 0))), (2.6, dict(hd=(8, 0, 0), nk=(-6, 0, 0), hr=(-0.050, 0.498, 0.206))), (3.0, dict(hr=(-0.043, 0.506, 0.211))), (3.5, PICK))
P('O', 'car_smash', (0, {}), (0.35, dict(hr=(-0.055, 0.740, 0.035), er=(-0.6, 0.2, -1), fr=(0.7, 0.3, 0.2), nr=(0.2, 0, -1), sp=(0, -26, 0), ch=(0, -16, 0), hd=(0, 30, 0), hl=(0.045, 0.700, 0.150), el=(1, -0.6, 0), fl=(-0.4, 0.8, 0), nl=(-0.5, 0, -1), pel=(0, -0.012, -0.03))), (0.5, dict(hr=(-0.015, 0.735, 0.135), er=(-0.4, 0, 1), sp=(10, 26, 0), ch=(6, 18, 0), hd=(12, -26, 0), pel=(0, -0.02, 0.045))), (0.7, {}), (1.2, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), hl=HANG_L, el=(0.5, -0.3, -1), fl=(0, -1, 0.1), nl=(-1, 0, 0), sp=(0, 0, 0), ch=(0, 0, 0), hd=(0, 0, 0), pel=(0, 0, 0))))
P('O', 'car_drag', (0, {}), (0.3, dict(hl=(0.060, 0.600, 0.245), hr=(-0.060, 0.610, 0.245), el=(1, -0.7, 0), er=(-1, -0.7, 0), fl=(-0.2, 0, 1), fr=(0.2, 0, 1), nl=(-1, -0.2, 0), nr=(1, -0.2, 0), sp=(18, 0, 0), pel=(0, -0.03, 0.03), sl=(0.07, 0.08, 8, 0, 0))), (0.45, {}), (0.85, dict(hl=(0.115, 0.560, 0.120), hr=(-0.045, 0.570, 0.135), sp=(-9, 24, 0), ch=(-4, 16, 0), pel=(0, -0.05, -0.075), sr=(-0.09, -0.15, 24, 0, 0))), (1.05, dict(hl=(0.200, 0.540, 0.020), hr=(0.060, 0.550, 0.120), sp=(-4, 34, 0), ch=(0, 24, 0))), (1.6, dict(hl=HANG_L, hr=HANG_R, el=(0.5, -0.3, -1), er=(-0.5, -0.3, -1), fl=(0, -1, 0.1), fr=(0, -1, 0.1), nl=(-1, 0, 0), nr=(1, 0, 0), sp=(0, 0, 0), ch=(0, 0, 0), pel=(0, 0, 0), sl=(0.066, 0.015, 8, 0, 0), sr=(-0.066, -0.015, 8, 0, 0))))
P('O', 'car_enter', (0, {}), (0.25, dict(pr=(0, -35, 0), sr=(-0.03, 0.06, 0, 0.10, 0), hl=(0.10, 0.74, 0.22), el=(1, -0.5, 0), fl=(0, 0.6, 0.8), nl=(0, -0.6, 0.8))), (0.6, dict(pr=(0, -70, 0), pel=(0.02, -0.12, 0.10), sp=(18, 0, 0), sr=(0.02, 0.24, -60, 0.05, 0))), (0.95, dict(pr=(0, -88, 0), pel=(0.02, -0.215, 0.22), sp=(4, 0, 0), sl=(0.06, 0.26, -80, 0.05, 0), hl=(0.12, 0.60, 0.25))))
P('O', 'car_exit', (0, dict(pr=(0, 88, 0), pel=(0, -0.215, -0.20), sl=(0.18, -0.16, 80, 0.02, 0), sr=(0.18, -0.24, -70, 0.02, 0), hr=(-0.06, 0.55, 0.0))), (0.35, dict(pr=(0, 50, 0), sl=(0.07, 0.02, 20, 0, 0), sp=(22, 0, 0), pel=(0, -0.16, -0.12))), (0.75, dict(pr=(0, 10, 0), pel=(0, -0.03, -0.01), sp=(12, 0, 0), sr=(-0.05, -0.06, 0, 0.03, 0))), (1.1, dict(pr=(0, 0, 0), pel=(0, 0, 0), sp=(0, 0, 0), sr=(-0.066, -0.015, 8, 0, 0), hr=HANG_R)))
P('O', 'throw', (0, {}), (0.4, dict(hr=(-0.150, 0.855, -0.085), er=(-1, 0.2, 0.2), fr=(0, 0.8, -0.6), nr=(0, 0.6, 1), ch=(-6, -26, 0), sp=(-5, -16, 0), pel=(0, -0.01, -0.03))), (0.6, dict(hr=(-0.060, 0.800, 0.245), er=(-1, -0.4, 0), fr=(0, 0.2, 1), nr=(0, -1, 0.3), ch=(10, 22, 0), sp=(8, 14, 0), pel=(0, -0.012, 0.04), sr=(-0.06, 0.06, 6, 0, 0))), (1.2, dict(hr=HANG_R, er=(-0.5, -0.3, -1), fr=(0, -1, 0.1), nr=(1, 0, 0), ch=(0, 0, 0), sp=(0, 0, 0), pel=(0, 0, 0))))


def curve(keys, t):
    """każdy parametr osobno: łagodne przejście między kluczami, w których został podany"""
    out = {}
    for k in REST:
        tk, vk = [0.0], [REST[k]]
        for tt, d in keys:
            if k not in d:
                if tk[-1] < tt: tk.append(tt); vk.append(vk[-1])
                continue
            if tk[-1] == tt: vk[-1] = d[k]
            else: tk.append(tt); vk.append(d[k])
        dflt = {'hl': HANG_L, 'hr': HANG_R, 'fl': (0, -1, 0.1), 'fr': (0, -1, 0.1), 'nl': (-1, 0, 0), 'nr': (1, 0, 0)}
        v = np.array([dflt[k] if x is None else x for x in vk], float); tk = np.array(tk)
        i = np.clip(np.searchsorted(tk, t, 'right') - 1, 0, max(len(tk) - 2, 0)); j = np.minimum(i + 1, len(tk) - 1)
        w = np.clip((t - tk[i]) / np.maximum(tk[j] - tk[i], 1e-6), 0, 1); w = (w * w * (3 - 2 * w))[:, None]
        out[k] = v[i] * (1 - w) + v[j] * w
    return out


def euler(v): v = np.radians(v); return roty(v[:, 1]) @ rotx(v[:, 0]) @ rotz(v[:, 2])


def frame3(y, x):
    """obrót: spoczynkowe -y -> y, spoczynkowe x -> x (zortogonalizowane)"""
    y = norm(-y); x = norm(x - y * (x * y).sum(-1, keepdims=True)); z = np.cross(x, y)
    return np.stack([x, y, z], -1)


def build(name, sk):
    kind, keys, br, o = CL[name]
    dur = keys[-1][0]; F = int(dur * FPS0) + 1; t = np.arange(F) / FPS0; c = curve(keys, t); piv = sk.piv
    seed = sum(map(ord, name)); w0 = 2 * np.pi / max(dur, 0.5); n = max(1, round(dur / 3.6)); ph = seed % 7
    osc = lambda k, p: np.sin(w0 * k * t + p)  # całkowita liczba okresów w pętli
    b = br * osc(n, ph)
    M = np.tile(np.eye(3), (F, 24, 1, 1)); root = c['pel'].copy()
    M[:, PELVIS] = euler(c['pr'])
    M[:, SPINE] = M[:, PELVIS] @ euler(c['sp'] + np.stack([0.5 * b, 0.4 * br * osc(1, ph + 1), 0.3 * br * osc(1, ph)], -1))
    M[:, CHEST] = M[:, SPINE] @ euler(c['ch'] + np.stack([-0.9 * b, 0 * t, 0 * t], -1))
    M[:, NECK] = M[:, CHEST] @ euler(c['nk']); M[:, HEAD] = M[:, NECK] @ euler(c['hd'] + np.stack([0.5 * b, 0.8 * br * osc(2, ph), 0.5 * br * osc(1, ph + 2)], -1))
    up = o.get('up')
    if not up:
        for it in range(2):  # miednica nie wyżej, niż sięgają nogi
            pos = sk.fk(M, root)
            for hb, sb, fb, s in ((LEG_L, SHIN_L, FOOT_L, 'sl'), (LEG_R, SHIN_R, FOOT_R, 'sr')):
                an = np.stack([c[s][:, 0], piv[fb][1] + c[s][:, 3], c[s][:, 1]], -1); an[:, 1] += np.sin(np.radians(c[s][:, 4])) * 0.055
                l = (np.linalg.norm(piv[sb] - piv[hb]) + np.linalg.norm(piv[fb] - piv[sb])) * 0.998; d = pos[:, hb] - an
                top = np.sqrt(np.maximum(l * l - d[:, 0] ** 2 - d[:, 2] ** 2, 1e-4)); ex = np.maximum(0, d[:, 1] - top); root[:, 1] -= ex
                pos[:, :, 1] -= ex[:, None]
    root = smooth(root, 2); pos = sk.fk(M, root)
    for hb, sb, fb, s, kn, sg in ((LEG_L, SHIN_L, FOOT_L, 'sl', 'kl', 1), (LEG_R, SHIN_R, FOOT_R, 'sr', 'kr', -1)):
        if up: break
        an = np.stack([c[s][:, 0], piv[fb][1] + c[s][:, 3], c[s][:, 1]], -1); an[:, 1] += np.sin(np.radians(c[s][:, 4])) * 0.055
        M[:, fb] = roty(np.radians(sg * c[s][:, 2])) @ rotx(np.radians(c[s][:, 4]))
        limb(sk, M, pos, hb, sb, fb, an, c[kn], False)
    for ab, fo, ha, h, e, f, nn, sg in ((ARM_L, FORE_L, HAND_L, 'hl', 'el', 'fl', 'nl', 1), (ARM_R, FORE_R, HAND_R, 'hr', 'er', 'fr', 'nr', -1)):
        j = 0.0025 * br * np.stack([osc(2, ph + sg), osc(1, ph + 2 * sg), osc(3, ph)], -1)
        # cele rąk idą za klatką piersiową (oddech, skręt tułowia nie odrywa ich od ciała), ale tylko częściowo
        M[:, ha] = frame3(c[f], -sg * c[nn])
        limb(sk, M, pos, ab, fo, ha, c[h] + j, c[e], True)
        ax = piv[ha] - piv[fo]; M[:, fo] = twist_half(M[:, fo], M[:, ha], ax / np.linalg.norm(ax))
    if up:
        M[:, PELVIS] = np.eye(3); root = root * 0
    r = Clip(); r.up, r.name, r.kind, r.stride, r.n, r.err = up or 0, name, kind, 0.0, 1, 0.0
    q = local(M); fps = o.get('fps', 15 if kind == 'L' else 20)
    k = max(2, round(dur * fps)); q, root = resample(cont(q), root, np.linspace(0, F - 1.001, k + 1))
    if kind == 'L': q, root = close(cont(q), root, max(2, k // 3))
    r.dur, r.fps = dur, k / dur
    q = norm(q); r.q, r.root = np.where(q[..., 3:] < 0, -q, q), root
    return r


def limb(sk, M, pos, a, b, c, tg, pole, arm):
    """dwukostna kinematyka odwrotna; bark/biodro w pos[:, a], koniec w tg, łokieć/kolano w stronę pole"""
    piv = sk.piv; S = pos[:, a]; l1 = np.linalg.norm(piv[b] - piv[a]); l2 = np.linalg.norm(piv[c] - piv[b])
    d = tg - S; L = np.linalg.norm(d, axis=-1); Lc = np.clip(L, 0.06, (l1 + l2) * 0.997); u = d / np.maximum(L, 1e-6)[:, None]
    p = pole - u * (pole * u).sum(-1, keepdims=True); p = norm(p)
    ca = np.clip((l1 * l1 + Lc * Lc - l2 * l2) / (2 * l1 * Lc), -1, 1); sa = np.sqrt(1 - ca * ca)
    K = S + u * (l1 * ca)[:, None] + p * (l1 * sa)[:, None]; E = S + u * Lc[:, None]
    ref = -p if arm else p  # przód ramienia patrzy w głąb zgięcia łokcia, przód uda w stronę kolana
    for bone, nxt, v in ((a, b, K - S), (b, c, E - K)):
        rest = piv[nxt] - piv[bone]; rn = rest / np.linalg.norm(rest); zf = np.array([0, 0, 1.0]); zf = zf - rn * (zf @ rn); zf /= np.linalg.norm(zf)
        v = norm(v); z = norm(ref - v * (ref * v).sum(-1, keepdims=True))
        A = np.stack([rn, zf, np.cross(rn, zf)], -1); B = np.stack([v, z, np.cross(v, z)], -1); M[:, bone] = B @ A.T
