"""Obsada gry -> assets/people/ludzie.bin (wymaga numpy, scipy, trimesh[embree], fast-simplification i zasobów MakeHuman CC0).

Uruchom: python3 skin.py && python3 people.py. Wynik jest w repozytorium, więc do zbudowania gry nie jest to potrzebne.
Format opisany w src/people.c.
"""
import functools
import hashlib
import inspect
import os
import pickle
import struct
import sys
import tempfile
import time
import zlib

import numpy as np
import trimesh
from scipy.spatial import cKDTree

import kosci
import szafa
import tailor as T
from body import (ARM_L, ARM_R, FORE_L, FORE_R, HAIR, HAND_L, HAND_R, HEAD, JAW, LEG_L, LID, NECK, Body, base)
from heads import WOODB, Head, canon, decimate, head_uv, rozetnij, rzadki, szew, tris, zejscie
from tailor import EYE, F_EYE, F_METAL, F_PLAIN, F_SKIN, METAL, SK, Out, Tailor, vnormals
from siatka import zlep

BODY = {
    'm0': dict(sex=1, old=0.20, muscle=0.42, weight=0.36),
    'm1': dict(sex=1, old=0.25, muscle=0.60, weight=0.50),
    'm2': dict(sex=1, old=0.45, muscle=0.62, weight=0.80),
    'f1': dict(sex=0, old=0.12, muscle=0.42, weight=0.43),
    'f2': dict(sex=0, old=0.55, muscle=0.42, weight=0.72),
    'd': dict(sex=1, old=-0.72, muscle=0.5, weight=0.45),
}
M1, M2, M3, M4, M5, K1, K2, K3, KID, M6, M7, M8, K4, K5, K6 = range(15)
IT = {'nose/nose-hump-incr': 0.35, 'nose/nose-scale-vert-incr': 0.2}
PIW, ORZ, NIE, SZA = range(4)  # tęczówki


def P(body, fit, face, old, hair='men', hat=None, iris=PIW, weight=None, sex=1, **kw):
    o = dict(body=body, fit=fit, face=face, old=old, hair=hair, hat=hat, iris=iris, sex=sex)
    o['weight'] = weight if weight is not None else {'m0': 0.38, 'm1': 0.50, 'm2': 0.78, 'f1': 0.42, 'f2': 0.68, 'd': 0.45}[body]
    o.update(kw)
    return o


D = lambda **k: (T.dress, k)  # kobiety i mundury: strój szyty w całości; mężczyźni: zestaw części z szafy (szafa.py)
ASIA = {'asian': 1.0}
CAST = {
    'vincenzo': P('m1', 'kosz+krawat+kam+mar+posz', M1, 0.18, hat='fedora', tilt=(.05, .03), amp=0.15, headscale=1.0, detail={'chin/chin-width-incr': .25, 'chin/chin-prominent-incr': .25, 'cheek/lr-cheek-bones-incr': .45, 'eyebrows/eyebrows-angle-down': .35, **IT}),
    'vincenzo_c': P('m1', 'kosz+krawat+kam+mar+posz', M1, 0.18, hat='cap', tilt=(.05, .03), amp=0.15, headscale=1.0, like='vincenzo'),
    'vincenzo_n': P('m1', 'kosz+krawat+kam+mar+posz', M1, 0.18, amp=0.15, headscale=1.0, like='vincenzo'),
    # ---- nowa fabuła
    'wujek': P('m1', 'kosz+krawat+plaszcz', M3, 0.55, 'men', hat='fedora', must='chevron', iris=ORZ, weight=0.60, tilt=(.05, .02), detail={'nose/nose-hump-incr': .55, 'nose/nose-volume-incr': .35, 'mouth/mouth-angles-up': .35, 'cheek/lr-cheek-volume-incr': .25}),
    'wujek_w': P('m1', 'kosz+krawat+kam+dewizka', M3, 0.55, 'men', must='chevron', iris=ORZ, weight=0.60, like='wujek', detail={'nose/nose-hump-incr': .55, 'nose/nose-volume-incr': .35, 'mouth/mouth-angles-up': .35, 'cheek/lr-cheek-volume-incr': .25}),
    'tessa': P('f1', D(wrap=True, sleeves='long'), K4, 0.0, 'bob', sex=0, iris=ORZ, amp=0.15, weight=0.36, detail={'head/head-oval': .4, 'eyes/lr-eye-scale-incr': .2, 'nose/nose-point-up': .2, 'nose/nose-volume-decr': .3, 'chin/chin-width-decr': .25, 'mouth/mouth-angles-up': .2}),
    'sandro': P('m0', 'kosz+krawat+mar+poszk', M1, 0.0, 'men', part=1, iris=ORZ, amp=0.15, detail={'chin/chin-prominent-incr': .2, 'cheek/lr-cheek-bones-incr': .4, 'chin/chin-width-decr': .2, **IT}),
    'tom': P('m1', 'koszn+mar', M7, 0.14, 'men', part=1, iris=NIE, detail={'head/head-rectangular': .35, 'chin/chin-cleft-incr': .4, 'mouth/mouth-angles-up': .25}),
    'hale': P('m1', 'kosz+krawat+plaszcz', M1, 0.46, 'men', hat='fedora', iris=SZA, tilt=(.0, .01), detail={'cheek/lr-cheek-inner-decr': .6, 'head/head-rectangular': .4, 'nose/nose-scale-horiz-decr': .3, 'mouth/mouth-lowerlip-volume-decr': .4}),
    'polityk': P('m1', 'kosz+krawat+kam+mar+posz', M3, 0.48, 'men', part=1, must='chevron', iris=ORZ, detail={'head/head-rectangular': .3}),
    'don': P('m2', 'kosz+krawat+kam+mar+poszk', M4, 0.62, 'men', must=None, weight=1.0, man=0.55, iris=ORZ, detail={'head/head-fat-incr': .5, 'neck/neck-double-incr': 1.0, 'nose/nose-hump-incr': .4, 'nose/nose-volume-incr': .35, 'cheek/lr-cheek-volume-incr': .65, 'cheek/lr-cheek-inner-incr': .3, 'neck/neck-scale-horiz-incr': .8, 'neck/neck-scale-depth-incr': .5, 'mouth/mouth-angles-down': .25}),
    'nico': P('m1', 'kosz+krawat+mar+posz', M1, 0.10, hat='fedora', tilt=(.10, .04), detail={'chin/chin-prominent-incr': .4, 'nose/nose-point-up': .2, 'mouth/mouth-angles-up': .3}),
    'lucia': P('f1', D(style='evening', long=True, beads=0.020), K6, 0.04, 'long', sex=0, amp=0, ear=1, weight=0.40, detail={
        'head/head-oval': .55, 'chin/chin-width-decr': .30, 'chin/chin-height-decr': .18, 'chin/chin-prominent-incr': .10, 'chin/chin-cleft-decr': .5, 'cheek/lr-cheek-bones-incr': .45, 'cheek/lr-cheek-volume-incr': .12, 'cheek/lr-cheek-inner-decr': .10,
        'nose/nose-scale-horiz-decr': .45, 'nose/nose-volume-decr': .40, 'nose/nose-point-width-decr': .45, 'nose/nose-point-up': .10, 'nose/nose-hump-decr': .15, 'nose/nose-width2-decr': .40, 'nose/nose-scale-vert-decr': .20, 'nose/nose-nostrils-width-decr': .35,
        'nose/nose-flaring-decr': .35, 'nose/nose-scale-depth-decr': .15, 'mouth/mouth-upperlip-volume-incr': .38, 'mouth/mouth-lowerlip-volume-incr': .42, 'mouth/mouth-cupidsbow-incr': .40, 'mouth/mouth-angles-up': .32, 'mouth/mouth-scale-horiz-decr': .10,
        'eyes/lr-eye-scale-incr': .25, 'eyes/lr-eye-corner2-up': .35, 'eyes/lr-eye-bag-decr': .60, 'eyebrows/eyebrows-trans-up': .06, 'eyebrows/eyebrows-angle-up': .22, 'eyebrows/eyebrows-trans-backward': .35, 'forehead/forehead-nubian-decr': .20,
        'forehead/forehead-scale-vert-decr': .45}),
    'sean': P('m1', 'kosz+krawat+mar+posz', M1, 0.15, hat='fedora', iris=NIE, tilt=(-.06, .03), detail={'head/head-rectangular': .5}),
    'paddy': P('m2', 'koszro+kam', M2, 0.55, hat='cap', iris=NIE, must='walrus', detail={'nose/nose-volume-incr': .6}),
    'doyle': P('m2', (T.uniform, {}), M2, 0.50, hat='police', iris=NIE, must='chevron', detail={'neck/neck-double-incr': .5}),
    'walsh': P('m1', 'kosz+krawat+plaszczp', M3, 0.45, 'men', hat='fedora', iris=SZA, detail={'head/head-rectangular': .5, 'chin/chin-cleft-incr': .5}),
    'gliniarz': P('m1', (T.uniform, {}), M1, 0.25, hat='police', iris=NIE),
    'gliniarz2': P('m2', (T.uniform, {}), M4, 0.55, hat='police', iris=PIW, must='walrus', detail={'nose/nose-volume-incr': .5, 'neck/neck-double-incr': .4}),
    'gliniarz3': P('m1', (T.uniform, {}), M3, 0.38, hat='police', iris=SZA, must='chevron', detail={'head/head-rectangular': .5, 'chin/chin-width-incr': .4}),
    'gliniarz4': P('m1', (T.uniform, {}), M2, 0.14, hat='police', iris=ORZ, detail={'chin/chin-prominent-incr': .35, 'cheek/lr-cheek-bones-incr': .4}),
    'motorniczy': P('m2', (T.uniform, dict(odznaka=False)), M2, 0.52, hat='kolej', iris=NIE, must='walrus', detail={'nose/nose-volume-incr': .4}),
    'konduktor': P('m1', (T.uniform, dict(odznaka=False)), M1, 0.30, hat='kolej', iris=PIW, must='chevron', detail={'head/head-oval': .4}),
    'konduktor2': P('m1', (T.uniform, dict(odznaka=False)), M3, 0.20, hat='kolej', iris=SZA, detail={'chin/chin-prominent-incr': .3}),
    'zbir': P('m1', 'kosz+krawat+mar2+posz', M2, 0.35, hat='fedora', detail={'nose/nose-scale-horiz-incr': .5, 'chin/chin-width-incr': .6, 'forehead/forehead-nubian-incr': .4}),
    'zbir2': P('m1', 'koszo+marr+pas', M8, 0.44, 'men', part=1, iris=ORZ, detail={'chin/chin-bones-incr': .5, 'chin/chin-width-incr': .5, 'forehead/forehead-nubian-incr': .3}),
    'dokowiec': P('m2', 'koszr+chustka+szelki', M2, 0.40, hat='cap', beard=1, must='walrus', iris=ORZ),
    'bokser': P('m2', (T.bare, {}), M2, 0.18, iris=NIE, weight=0.55, detail={'nose/nose-scale-horiz-incr': .7, 'nose/nose-hump-decr': .4, 'chin/chin-width-incr': .7}),
    'piekarz': P('m2', (T.apron, {}), M3, 0.55, 'old', hat='toque', must='handle', iris=ORZ, detail={'cheek/lr-cheek-volume-incr': .6}),
    'feliks': P('m0', 'kosz+krawat+kam+dewizka', M5, 0.72, 'bald', must='handle', glasses=1, iris=SZA),
    'santo': P('m0', 'kosz+krawat+kam+dewizka', M1, 0.10, hat='cap', tilt=(-.07, -.02), detail={'chin/chin-width-decr': .4}),
    'gazeciarz': P('d', 'kosz+szelki', KID, -0.72, hat='cap', tilt=(-.08, -.03), iris=ORZ, amp=0.2),
    'fabrizio': P('m1', 'kosz+krawat+kam+mar+posz', M4, 0.80, 'old', must='pencil', iris=SZA, detail={'head/head-rectangular': .6, 'cheek/lr-cheek-inner-decr': .5, 'nose/nose-hump-incr': .6}),
    'bosman': P('m2', 'golf+bosmanka', M4, 0.70, 'old', hat='navy', beard=1, must='walrus', iris=NIE),
    'sedzia': P('m1', 'kosz+krawat+kam+dewizka', M4, 0.75, 'old', must='walrus', glasses=1, iris=SZA),
    'mickey': P('m0', 'koszr+chustka+szelki', M1, 0.0, hat='cap', iris=NIE, tilt=(-.05, .03), detail={'chin/chin-width-decr': .5, 'head/head-oval': .4, 'nose/nose-point-up': .4}),
    'kelner': P('m0', 'kosz+muszka+kam', M1, 0.20, 'men', part=1, must=None, detail={'nose/nose-hump-incr': .5}),
    'helena': P('f2', D(sleeves='long'), K3, 0.90, None, hat='scarf', sex=0, iris=NIE),
    'pan': P('m1', 'kosz+krawat+kam+mar', M3, 0.40, 'men', hat='fedora', iris=ORZ, detail={'cheek/lr-cheek-inner-decr': .3}),
    'pani': P('f1', D(wrap=True), K4, 0.18, 'short', hat='brim', tilt=(-.07, .01), sex=0, iris=NIE, beads=0, detail={'cheek/lr-cheek-bones-incr': .35, 'chin/chin-width-decr': .2, 'nose/nose-volume-decr': .3}),
    'robotnik': P('m2', 'koszr+ogr', M2, 0.30, hat='cap', iris=ORZ, weight=0.62),
    'menel': P('m0', 'kosz+szalik+plaszcz', M4, 0.70, 'old', beard=1, must='walrus', iris=SZA, weight=0.25, detail={'cheek/lr-cheek-inner-decr': .7}),
    'mafioso': P('m1', 'kosz+krawat+kam+mar', M2, 0.28, 'men', hat='cap', tilt=(.05, .02), iris=ORZ, detail={'cheek/lr-cheek-bones-incr': .5, 'chin/chin-width-incr': .4, **IT}),
    'lucky': P('m1', 'kosz+krawat+mar2+posz+getry', M2, 0.35, hat='fedora', tilt=(.13, .04), must='pencil', detail={'mouth/mouth-angles-up': .4, **IT}),
    'bronek': P('m2', 'koszro+kam', M7, 0.16, 'men', hat='cap', iris=NIE, weight=0.62, tilt=(-.06, .03), detail={'nose/nose-scale-horiz-incr': .5, 'chin/chin-width-incr': .5, 'mouth/mouth-angles-up': .4, 'head/head-square': .4}),
    'zoska': P('f1', D(apr=True), K2, 0.10, 'bun', sex=0, iris=NIE),
    'ksiadz': P('m1', (T.cassock, {}), M4, 0.60, 'old', iris=SZA, detail={'mouth/mouth-angles-up': .3}),
    'mama': P('f2', D(sleeves='long'), K3, 0.75, 'bun', sex=0, detail={**IT}),
    'janek': P('m0', 'kosz+szelki', M1, 0.02, hat='cap', tilt=(-.08, -.03), iris=NIE, detail={'chin/chin-width-decr': .3}),
    'lee': P('m1', 'kosz+szata', M4, 0.62, 'old', must='pencil', race=ASIA),
    'triada': P('m1', 'kosz+pas', M1, 0.20, hat='cap', race=ASIA),
    'kane': P('m2', 'kosz+krawat+kam+mar+posz+getry', M4, 0.72, 'old', hat='top', must='walrus', cigar=1, iris=NIE, detail={'neck/neck-double-incr': .9, 'cheek/lr-cheek-volume-incr': .8}),
    'ochroniarz': P('m2', 'kosz+krawat+plaszcz', M2, 0.30, hat='fedora', weight=0.60, detail={'chin/chin-width-incr': .7, 'head/head-square': .6}),
    'russo': P('m1', 'kosz+krawat+mar+posz', M2, 0.45, hat='fedora', tilt=(.09, .03), cigar=1, detail={'nose/nose-hump-incr': .8, 'nose/nose-scale-depth-incr': .5}),
    'agent': P('m1', 'kosz+krawat+mar+posz', M1, 0.35, hat='fedora', iris=SZA, detail={'head/head-square': .5, 'chin/chin-cleft-incr': .4}),
    'gino': P('m1', 'koszro+kam', M2, 0.40, hat='cap', must='chevron'),
    'silvio': P('m0', 'kosz+krawat+kam+mar+posz', M4, 0.70, 'old', detail={'cheek/lr-cheek-inner-decr': .5, 'nose/nose-scale-vert-incr': .5}),
    'sal': P('m2', 'kosz+krawat+mar2+posz', M2, 0.45, hat='fedora', tilt=(.12, .04), must='pencil', cigar=1, detail={'neck/neck-double-incr': .6, 'nose/nose-volume-incr': .6}),
    'dolores': P('f1', D(style='evening', long=True), K1, 0.08, 'bob', sex=0, ear=1, amp=0.25, detail={'eyes/lr-eye-corner2-up': .4}),
    'flapper': P('f1', D(style='evening', beads=0.075), K1, 0.02, 'short', hat='cloche', sex=0, iris=SZA, ear=1),
    'muzyk': P('m1', 'kosz+muszka+mar', M1, 0.25, 'men', must='pencil', race={'african': 0.55, 'caucasian': 0.45}),
    'barman': P('m1', 'kosz+muszka+kam+fartuch', M1, 0.36, 'men', part=1, must='chevron', iris=ORZ, detail={'nose/nose-hump-incr': .4}),
    'kessler': P('m1', 'kosz+krawat+plaszczp', M1, 0.35, hat='fedora', iris=NIE, detail={'cheek/lr-cheek-inner-decr': .4, 'head/head-rectangular': .5}),
    'bokser2': P('m2', (T.bare, {}), M2, 0.20, weight=0.50, race={'african': 0.6, 'caucasian': 0.4}, detail={'chin/chin-width-incr': .5}),
    'pan2': P('m2', 'kosz+krawat+mar2+posz', M3, 0.55, 'old', hat='fedora', must='chevron', iris=ORZ),
    'pan3': P('m0', 'kosz+krawat+kam+dewizka', M1, 0.30, 'men', part=1, glasses=1, iris=ORZ),
    'elegant': P('m1', 'kosz+krawat+plaszcz', M4, 0.62, 'old', hat='fedora', must='chevron', iris=SZA),
    'pani2': P('f1', D(beads=0.020), K2, 0.30, 'bob', sex=0, iris=NIE, ear=1),
    'pani3': P('f1', D(wrap=True, sleeves='long'), K2, 0.25, 'short', hat='cloche', sex=0),
    'robotnik2': P('m1', 'koszr+ogr', M8, 0.42, 'men', hat='cap', iris=NIE, detail={'chin/chin-width-incr': .4, 'head/head-square': .4}),
    'marynarz': P('m2', 'golf+bosmanka', M2, 0.30, hat='navy', beard=1, must='chevron', iris=NIE, weight=0.55),
}


for a_ in CAST.values():  # ta sama osoba w innym nakryciu głowy
    if 'like' in a_ and 'detail' not in a_:
        a_.update({k: v for k, v in CAST[a_['like']].items() if k in ('detail', 'iris', 'weight', 'race', 'part')})


# ---------------------------------------------------------------- mieszkańcy: głowy i stroje, z których gra składa przechodniów
W_ = lambda **k: (T.wcoat, k)
EXTRA_FITS = [('f1', W_()), ('f1', W_(fur=False)), ('f1', D(sleeves='long')), ('f1', D(sleeves='long', long=True)), ('f2', D()), ('f2', W_()), ('d', D()), ('f2', D(wrap=True))]
SZAFY = ('m0', 'm1', 'm2', 'd')  # budowy ciała, które mają szafę


HATL = {None: 'n', 'fedora': 'f', 'cap': 'c', 'bowler': 'b', 'boater': 's', 'cloche': 'l', 'brim': 'r', 'beret': 't'}


def residents():
    """x_<budowa>_<nr><rasa><wiek><kapelusz>[b/g]: losowane raz, stałym ziarnem"""
    r = np.random.default_rng(1933)
    out = {}
    fit = {'m0': 'kosz+krawat+kam', 'm1': 'kosz+krawat+mar', 'm2': 'kosz+krawat+mar2', 'f1': D(), 'f2': D(sleeves='long'), 'd': 'kosz+szelki'}
    for body, n in (('m1', 17), ('m2', 10), ('m0', 9), ('f1', 16), ('f2', 7), ('d', 6)):
        man = body[0] == 'm'
        for i in range(n):
            girl = body == 'd' and i % 2 == 1
            old = -0.72 if body == 'd' else float(np.clip((i + 0.5) / n * 0.95 + r.uniform(-0.06, 0.06), 0.02, 0.95)) if body != 'f2' else r.uniform(0.35, 0.95)
            q = r.random()
            race, rc = ({'african': 0.75, 'caucasian': 0.25}, 'a') if q < 0.16 else ({'asian': 0.9, 'caucasian': 0.1}, 's') if q < 0.21 else (None, 'w')
            if man:
                face = M1 if old < 0.30 else M2 if old < 0.52 else M3 if old < 0.62 else M4
                hair = str(r.choice(['men', 'men', 'peak'])) if old < 0.45 else 'old'
                hat = r.choice(['fedora', 'cap', 'bowler', 'boater', ''], p=[0.36, 0.24, 0.12, 0.08, 0.20]) or None
                if old > 0.5 and r.random() < 0.22:
                    face, hair = M5, 'bald'
                a = P(body, fit[body], face, old, hair, hat=hat, race=race)
                if r.random() < 0.34:
                    a['must'] = str(r.choice(['chevron', 'pencil', 'handle', 'walrus'], p=[0.4, 0.3, 0.15, 0.15]))
                if old > 0.35 and r.random() < 0.12:
                    a['beard'] = 1; a['must'] = 'walrus'
                if hair in ('men', 'peak') and r.random() < 0.4:
                    a['part'] = 1
                if r.random() < 0.05:
                    a['cigar'] = 1
            elif body == 'd':
                a = P('d', fit['d'], KID, old, 'bob' if girl else 'men', hat=('beret' if r.random() < 0.5 else None) if girl else r.choice(['cap', '']) or None, race=race, amp=0.25)
            else:
                face = K1 if old < 0.24 else K2 if old < 0.6 else K3
                hat = r.choice(['cloche', 'brim', 'beret', ''], p=[0.30, 0.24, 0.14, 0.32]) or None
                hair = str(r.choice(['short', 'bob', 'long', 'bun'])) if old < 0.6 else 'bun'
                if hat in ('cloche',):
                    hair = 'short'
                a = P(body, fit[body], face, old, hair, hat=hat, sex=0, race=race, amp=0.24)
                if old < 0.6 and r.random() < 0.5:
                    a['ear'] = 1
            if body != 'd' and r.random() < (0.30 if old > 0.5 else 0.10):
                a['glasses'] = 1
            a['iris'] = PIW if race else int(r.integers(0, 4))
            a['face'] = {M1: (M1, M7), M2: (M2, M6, M2, M8), M3: (M3, M8), K1: (K1, K6, K4), K2: (K2, K4, K2), K3: (K3, K5)}.get(a['face'], (a['face'],))[(i * 7 + int(old * 97)) % {M1: 2, M2: 4, M3: 2, K1: 3, K2: 3, K3: 2}.get(a['face'], 1)]
            if race and a['face'] in (M7, K4):  # piegi zostają przy jasnej cerze
                a['face'] = {M7: M1, K4: K2}[a['face']]
            a['weight'] = float(np.clip(a['weight'] + r.uniform(-0.14, 0.14), 0.15, 0.95))
            a['tilt'] = (float(r.uniform(-0.08, 0.10)), float(r.uniform(-0.02, 0.05)))
            out[f'x_{body}_{i:02d}{rc}{int(max(old, 0) * 99):02d}{HATL[a["hat"]]}{"g" if girl else "b" if body == "d" else ""}'] = a
    # te same twarze bez nakrycia głowy (w mieszkaniu, w łóżku): litera h na końcu nazwy
    twin = {'m1': (0, 2, 3, 4, 5, 7, 8, 9, 10, 12, 14), 'm2': (0, 1, 4, 6, 7, 9), 'm0': (1, 2, 4, 5, 7, 8), 'f1': (2, 5, 6, 8, 10, 13), 'f2': (1, 2, 5)}
    for k, a in list(out.items()):
        _, body, x = k.split('_')
        if a['hat'] and int(x[:2]) in twin.get(body, ()):
            out[f'x_{body}_{x[:5]}nh'] = {**a, 'hat': None}
    return out


def hemi(n, k, rng):
    """k kierunków ważonych cosinusem wokół każdej normalnej"""
    u, a = rng.random((len(n), k)), rng.random((len(n), k)) * 2 * np.pi
    r = np.sqrt(u)
    t = np.cross(n, np.where(np.abs(n[:, :1]) < 0.8, [[1.0, 0, 0]], [[0, 1.0, 0]]))
    t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
    b = np.cross(n, t)
    return (t[:, None] * (r * np.cos(a))[..., None] + b[:, None] * (r * np.sin(a))[..., None] + n[:, None] * np.sqrt(1 - u)[..., None]).reshape(-1, 3)


def ao(Pt, N, mesh, k=40, seed=0, off=0.0016):
    d = hemi(N, k, np.random.default_rng(seed))
    o = np.repeat(Pt + N * off, k, 0)
    hit = mesh.ray.intersects_any(o, d).reshape(-1, k)
    v = 1 - hit.mean(1)
    return np.clip(0.30 + 0.70 * v ** 0.9 * 1.12, 0.25, 1.0)


def zaglebienia(Pt, N, mesh, R=0.014, k=48, seed=5):
    """normalna w fałdzie (kącik ust, brzeg powieki, muszla ucha) patrzy tam, skąd dochodzi światło, a nie w ściankę fałdu; bez tego
    maleńkie ścianki zwrócone do góry świecą w słońcu na biało. Zwraca (normalne, jak głęboko w fałdzie 0..1)"""
    d = hemi(N, k, np.random.default_rng(seed))
    o = np.repeat(Pt + N * 0.0004, k, 0)
    loc, r, _ = mesh.ray.intersects_location(o, d, multiple_hits=False)
    t = np.full(len(o), 1.0); t[r] = np.minimum(np.linalg.norm(loc - o[r], axis=1) / R, 1)
    t = t.reshape(-1, k)
    w = T.smooth(0.20, 0.65, 1 - t.mean(1))
    b = (d.reshape(-1, k, 3) * (t ** 2 + 0.02)[..., None]).sum(1)
    b /= np.maximum(np.linalg.norm(b, axis=1, keepdims=True), 1e-9)
    n = N * (1 - w)[:, None] + b * w[:, None]
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9), w


def skin_faces(b, info):
    """odsłonięta skóra: dłonie, przedramiona, dekolt, łydki (bez głowy, która jest osobną siatką)"""
    G, Y = b.G[:13380], b.P[:13380, 1]
    arms = G[:, [ARM_L, ARM_R, FORE_L, FORE_R, HAND_L, HAND_R]].sum(1)
    F = canonbody()
    k = (arms > 0.4) & (Y < info['hands'] + 0.014)
    if info.get('bare'):
        k = ((arms > 0.02) | (Y > info['neck'])) & (G[:, [HAND_L, HAND_R]].sum(1) < 0.5)
        k |= (Y < b.piv[LEG_L][1] - 0.02) & (Y > 0.10) & (arms < 0.5)
    if info.get('evening'):
        k |= (Y > info['neck']) | (arms > 0.02)
    elif info.get('legs'):  # rozchylony kołnierz sukienki: skóra aż po dekolt
        k |= (Y > info['neck'] - 0.035 * (np.abs(b.P[:13380, 0]) < 0.060)) & (arms < 0.2)
    if info.get('open'):  # rozpięta koszula: skóra mostka
        k |= (Y > info['neck'] - info['open']) & (np.abs(b.P[:13380, 0]) < 0.045) & (b.P[:13380, 2] > b.piv[NECK][2] - 0.01) & (arms < 0.2)
    if info.get('legs'):
        k |= (Y < b.piv[LEG_L][1] - 0.06) & (Y > 0.018) & (arms < 0.5)
    # szyja: także ściany przecinające granicę z siatką głowy, żeby na styku nie było dziurek
    seam = (Y > info['neck']) & (Y > canon()['ycut'] - 0.012)
    return F[(k | seam)[F].all(1)]


def canonbody():
    F, g = base()[2], base()[4]
    c = canon()
    key = {tuple(sorted(f)) for f in c['F'].tolist()}
    f = F[g == 'body']
    return f[[tuple(sorted(x)) not in key for x in f.tolist()]]


def twarda_klatka(P, ysh, k):
    from scipy.spatial import cKDTree
    x, y = np.abs(P[:, 0]), P[:, 1]
    g = lambda q, c, s: np.exp(-((q - c) / s) ** 2)
    w = g(x, 0.044 * k, 0.034 * k) * g(y, ysh - 0.115 * k, 0.046 * k) * (P[:, 2] > 0.01)
    for _ in range(3):  # wygładzenie po równych odległościach, a nie po oczkach siatki (te są przy sutku dziesięć razy gęstsze)
        d, j = cKDTree(P).query(P, k=160, distance_upper_bound=0.024)
        ok = np.isfinite(d); j = np.where(ok, j, 0)
        a = np.where(ok, np.exp(-(np.where(ok, d, 0) / 0.013) ** 2), 0)
        a = a / np.maximum((np.where(ok, np.exp(-(np.linalg.norm(P[j] - P[:, None], axis=2) / 0.006) ** 2), 0)).sum(1, keepdims=True), 1e-9)[j[:, 0]]
        S = (P[j] * a[..., None]).sum(1) / a.sum(1, keepdims=True)
        P = P + (S - P) * (0.75 * w)[:, None] * np.array([0.2, 0.2, 1.0])
    return P


@functools.lru_cache(1)
def uv_punktow():
    """(19158, 4) numery uv każdego punktu ciała; pierwszy jak dotąd, dalsze ma tylko punkt na szwie rozkładu"""
    F0, Fu, g = base()[2], base()[3], base()[4]; m = np.full(19158, 0); f, u = F0[g == 'body'], Fu[g == 'body']; m[f.ravel()] = u.ravel(); C = np.repeat(m[:, None], 4, 1); n = np.ones(19158, int)
    for v, k in np.unique(np.c_[f.ravel(), u.ravel()], axis=0):
        if k != m[v] and n[v] < 4: C[v, n[v]] = k; n[v] += 1
    return C, n


def szew_uv(i, F3, P):
    """trójkąty na szwie rozkładu dostają uv z jednej strony szwu: punkt szwu się podwaja (to samo miejsce, inna faktura). Bez tego faktura skóry ściskała się tam w smugi.
    Zwraca: które punkty powielić, uv wszystkich punktów, siatki. Trójkąt, któremu uproszczenie zabrało punkty szwu, przedłuża uv od swojego pierwszego rogu."""
    C, n = uv_punktow(); vt = base()[1] * 4 * [1, -1]; C = C[i]; skad = list(range(len(i))); uv = [vt[c] for c in C[:, 0]]; nowe = {}; out = []; kom = np.array(list(np.ndindex(4, 4, 4)))
    dl = lambda T: np.linalg.norm(T - np.roll(T, 1, -2), axis=-1)
    for f in F3:
        f = np.array(f); U = vt[C[f]]; T = np.stack([U[:, 0][:, kom[:, 0]], U[:, 1][:, kom[:, 1]], U[:, 2][:, kom[:, 2]]], 2); d = dl(T).sum(-1) + kom.sum(1) * 1e-6; j = d.argmin(1); k = kom[j]; T = T[np.arange(len(f)), j]
        g = dl(T).max(1) / np.maximum(dl(P[f]).max(1), 1e-4); zly = g > 3 * np.median(g); f2 = f.copy()
        for t, c in zip(*np.nonzero(k > 0)):
            if not zly[t]:
                w = (f[t, c], C[f[t, c], k[t, c]])
                if w not in nowe: nowe[w] = len(skad); skad.append(f[t, c]); uv.append(vt[w[1]])
                f2[t, c] = nowe[w]
        out.append((f2, np.flatnonzero(zly)))
    # przedłużenie: najlepsze przybliżenie liniowe uv wokół pierwszego rogu, liczone z jego dobrych trójkątów
    F3 = []
    for f2, zle in out:
        for t in zle:
            v = f2[t, 0]; s = np.unique(f2[np.isin(f2, [v]).any(1) & ~np.isin(np.arange(len(f2)), zle)]); s = s[s != v]
            if len(s) < 2: continue
            X = np.array([P[skad[q]] - P[skad[v]] for q in s]); Y = np.array([uv[q] - uv[v] for q in s]); J = np.linalg.lstsq(np.r_[X, np.eye(3) * 1e-3], np.r_[Y, np.zeros((3, 2))], rcond=None)[0]
            for c in (1, 2): q = skad[f2[t, c]]; f2[t, c] = len(skad); skad.append(q); uv.append(uv[v] + (P[q] - P[skad[v]]) @ J)
        F3.append(f2)
    return np.array(skad), np.array(uv), F3, sum(len(z) for _, z in out)


def add_skin(o, b, info, budget=(2600, 420, 90)):
    f = skin_faces(b, info)
    if not len(f):
        return
    i, inv = np.unique(f, return_inverse=True)
    t = tris(inv.reshape(-1, 4))
    P_ = b.P[i]
    if info.get('bare') and b.build[0] != 'f':  # klatka z twardych mięśni: płaska, bez miękkiego zwisu pod piersią
        P_ = twarda_klatka(P_, b.piv[ARM_L][1], b.P[:, 1].max() / 0.92)
    ring = np.isin(i, canon()['ring'])  # wspólny brzeg z głową: tych punktów nic nie przesuwa
    pod = not info.get('evening') and not info.get('bare')
    rP, rN = szew(b, pod)
    at = {int(q): k for k, q in enumerate(canon()['ring'])}; at = np.array([at.get(int(q), -1) for q in i[ring]], int)
    big = len(t) / 3000
    n = [int(x * max(1, min(big, 1.6))) for x in budget]
    N = vnormals(P_, t)
    if info.get('evening'):  # pod brzegiem sukni skóra cofnięta, żeby nie przebijała
        P_ = P_ - N * (0.0030 * (1 - T.smooth(info['neck'] + 0.020, info['neck'] + 0.050, P_[:, 1])) * (b.G[i][:, [FORE_L, FORE_R, HAND_L, HAND_R]].sum(1) < 0.3) * (P_[:, 1] > b.piv[LEG_L][1]))[:, None]
    if pod:  # skóra przy karku schowana pod ramionami ubrania; przy szwie tak samo jak brzeg głowy
        nb = T.smooth(0.026, 0.040, np.abs(P_[:, 0])) * (P_[:, 1] > info['neck'] - 0.03) * (b.G[i][:, [FORE_L, FORE_R, HAND_L, HAND_R]].sum(1) < 0.05) * T.smooth(canon()['ycut'] + 0.004, canon()['ycut'] - 0.012, canon()['P'][i, 1])
        P_ = P_ - N * (0.0065 * nb)[:, None] - np.array([0, 1.0, 0]) * zejscie()[i][:, None]
    if info.get('sama'):  # skóra jako osobna część szafy: co ją zakrywa, wiadomo dopiero przy składaniu, więc tułów cofa się cały o włos
        P_ = P_ - N * (0.0030 * T.smooth(canon()['ycut'] - 0.004, canon()['ycut'] - 0.030, P_[:, 1]) * (b.G[i][:, [FORE_L, FORE_R, HAND_L, HAND_R]].sum(1) < 0.3))[:, None]
    elif info.get('evening') or info.get('legs') or info.get('bare') or info.get('open'):  # skóra przykryta materiałem znika, a przy brzegu chowa się głębiej
        m = trimesh.Trimesh(np.concatenate(o.P), np.concatenate(o.F[0]), process=False)
        hit = m.ray.intersects_location(P_ - N * 0.004, N, multiple_hits=False)
        cov = np.zeros(len(P_), bool); cov[hit[1]] = np.linalg.norm(hit[0] - (P_ - N * 0.004)[hit[1]], axis=1) < 0.024
        # ręka opuszczona przy spódnicy nie jest nią przykryta: rękę zasłania tylko rękaw, a tułów tylko to, co nie jest rękawem
        AR = [ARM_L, ARM_R, FORE_L, FORE_R, HAND_L, HAND_R]
        reka = b.G[i][:, AR].sum(1) > 0.5
        rekaw = np.isin(np.concatenate(o.b1), AR)[m.faces].sum(1) >= 2
        zla = np.zeros(len(P_), bool); zla[hit[1]] = rekaw[hit[2]] != reka[hit[1]]
        cov &= ~(zla & (P_[:, 1] < b.piv[ARM_L][1] - 0.06))
        rim = np.zeros(len(P_), bool); rim[t[~cov[t].all(1)].ravel()] = True  # pierwszy rząd pod brzegiem zostaje
        neck = (P_[:, 1] > info['neck'] - max(0.040, info.get('open') or 0)) & (np.abs(P_[:, 0]) < 0.060)  # w wycięciu pod kołnierz zagląda się z góry i z boku: tu skóra zostaje cała
        t = t[~(cov & ~rim & ~neck)[t].all(1)]
        t = t[~cov[t].all(1) | rim[t].all(1) | neck[t].all(1)]
        P_ = P_ - N * ((0.0022 + 0.0020 * (neck & (not info.get('evening')))) * cov)[:, None]
    P_[ring] = rP[at]; N[ring] = rN[at]
    lock = np.flatnonzero(ring)
    if len(lock):  # daleko: ten sam rzadki pierścień co w głowie
        no = np.full(19158, -1); no[i] = np.arange(len(i))
        z, na = rzadki(); ok = (no[z] >= 0) & (no[na] >= 0); far = zlep(t, no[z][ok], no[na][ok])
        F3 = [decimate(P_, t, n[0], lock), decimate(P_, t, n[1] + 60, lock), decimate(P_, far, n[2] + 30, np.unique(no[na][ok]))]
    else:
        F3 = [decimate(P_, t, x) for x in n]
    W4, r2 = b.top4(i), np.flatnonzero(ring); a1, a2, w2 = b.top2(i[r2]); W4[0][r2] = np.c_[a1, a2, 0 * a1, 0 * a1]; W4[1][r2] = np.c_[1 - w2, w2, 0 * w2, 0 * w2]  # pierścień szyi: dwie kości, dokładnie jak w siatce głowy
    K = kosci.skin4(b.build, i, W4); s, vt, F3, _ = szew_uv(i, F3, P_)
    o.add(P_[s], vt, SK, F_SKIN, [k[s] for k in K], F3, 1, N[s])


def one_outfit(key, b, fn, kw):
    t = Tailor(b, seed=3)
    info = fn(t, seed=zlib.crc32(key.encode()) % 97, **kw)
    add_skin(t.o, b, info)
    return t.o.done()


def merged(o, P2, F2):
    return trimesh.Trimesh(np.r_[o.P, P2], np.r_[o.F[0], F2 + len(o.P)], process=False)


# ---------------------------------------------------------------- zapis
def delta(a):
    a = np.asarray(a).astype(np.int64)
    return np.diff(a, axis=0, prepend=np.zeros((1,) + a.shape[1:], np.int64))


def put16(a):
    d = (delta(a).T.ravel()) & 0xFFFF
    return (d & 255).astype(np.uint8).tobytes() + (d >> 8).astype(np.uint8).tobytes()


def put8(a):
    return (delta(a).T.ravel() & 255).astype(np.uint8).tobytes()


Q = 24000.0
UVQ = 4096.0


# kolejność warstw 0..12 (0 = skóra, 12 = wierzch): gdy w ruchu dwie warstwy miną się o parę milimetrów, silnik zostawia na wierzchu tę wyższą (r_draw_skin)
SUITLIKE = {T.SK: 0, T.HR: 3, T.SHIRT: 3, T.TIE: 6, T.PANTS: 4, T.TOP2: 8, T.TOP: 12, T.SHOES: 2, T.BLACK: 13, T.METAL: 13, T.WHITE: 13}
LAYERS = {'dress': {T.TOP: 8, T.TOP2: 10}, 'cassock': {T.TOP2: 11}, 'wcoat': {T.TOP2: 11}, 'bare': {T.TIE: 12, T.TOP2: 7}}


def outfit_layers(fn, o, piv):
    m = np.zeros(32, int)
    for d in (SUITLIKE, LAYERS.get(fn, {})):
        for s, v in d.items():
            m[s] = v
    l = m[o.slot].astype(float)
    y = o.P[:, 1]
    l = np.where(o.slot == T.SHOES, np.maximum(l, 12 * (1 - T.smooth(0.010, 0.030, y))), l)  # podeszwa stoi na ziemi
    hand = np.isin(o.b1, (HAND_L, HAND_R)) | (o.b1 >= 40)
    return np.where((o.slot == T.SK) & hand, 12 * T.smooth(0.004, 0.020, piv[HAND_L][1] - y), l)  # dłoń leży na ubraniu, ale nadgarstek chowa się w rękawie


def head_layers(o, piv):
    """dodatki głowy: zarost tuż nad skórą, długie włosy na kołnierzu, kapelusz nad włosami"""
    m = np.full(32, 12)
    m[T.HR] = 3; m[T.SK] = 0; m[T.EYE] = 0; m[T.TEETH] = 0; m[T.METAL] = 4; m[T.BLACK] = 4
    l = m[o.slot].astype(float)
    return np.where(o.slot == T.HR, l + 9 * (1 - T.smooth(piv[NECK][1] - 0.005, piv[NECK][1] + 0.030, o.P[:, 1])), l)


def part_order(o):
    """kolejność wierzchołków wg pierwszego użycia: pamięć podręczna GPU i lepsza kompresja"""
    F = o.F
    used = np.unique(np.concatenate([f.ravel() for f in F])) if sum(map(len, F)) else np.zeros(0, int)
    first = np.unique(F[0].ravel(), return_index=True)
    order = first[0][np.argsort(first[1])]
    rest = np.setdiff1d(used, order)
    return np.r_[order, rest].astype(int)


def part_bytes(o, lay):
    F, order = o.F, part_order(o)
    m = np.full(len(o.P), -1)
    m[order] = np.arange(len(order))
    assert len(order) < 65536
    pos = np.round(o.P[order] * Q)
    uv = np.round(o.uv[order] * UVQ)
    uv[:, 0] -= 0
    assert np.abs(pos).max(initial=0) < 32768, 'pozycja poza zakresem'
    uv = np.clip(uv, -32767, 32767)
    nrm = np.round(np.nan_to_num(o.N[order]) * 127)
    b = struct.pack('<I', len(order)) + put16(pos) + put8(nrm) + put16(uv)
    b += put8(o.slot[order]) + put8(o.fab[order].astype(int) + 16 * np.round(np.clip(lay[order], 0, 13)).astype(int)) + put8(np.round(np.clip(o.sh[order], 0, 1) * 255))
    b += put8(o.b1[order]) + put8(o.b2[order]) + put8(np.round(np.clip(o.w2[order], 0, 0.5) * 255)) + put8(np.round(o.ed[order] * 255))
    b += put8(o.b3[order]) + put8(o.b4[order]) + put8(np.round(o.w3[order] * 255)) + put8(np.round(o.w4[order] * 255))
    for f in F:
        b += struct.pack('<I', f.size) + put16(m[f].ravel())
    return b


def fit_key(a):
    if isinstance(a['fit'], str):
        return a['body'] + '=' + a['fit']
    fn, kw = a['fit']
    return a['body'] + '_' + fn.__name__ + '_' + '_'.join(f'{k}{v}' for k, v in sorted(kw.items()))


def kept(files):
    """wynik zostaje na dysku pod skrótem źródeł i argumentów: poprawka jednej części nie przelicza reszty"""
    def dec(fn):
        import functools
        here = os.path.dirname(os.path.abspath(__file__))
        src = inspect.getsource(fn) + ''.join(inspect.getsource(f) for f in (skin_faces, canonbody, szew_uv, add_skin, one_outfit, cien))  # to, co w tym pliku wpływa na wynik
        h0 = hashlib.sha1(b''.join(open(os.path.join(here, f), 'rb').read() for f in files) + src.encode()).hexdigest()

        @functools.wraps(fn)
        def f(*a):
            d = os.path.join(os.environ.get('KX_CACHE', os.path.join(tempfile.gettempdir(), 'kx_people')), fn.__name__)
            q = [(v.__name__ if callable(v) else v) for x in a for v in ([x] if not isinstance(x, dict) else [(k, (y[0].__name__, y[1]) if k == 'fit' and not isinstance(y, str) else y) for k, y in sorted(x.items())]) if not isinstance(x, Out)]
            q += [hashlib.sha1(x.P.tobytes() + x.sh.tobytes()).hexdigest() for x in a if isinstance(x, Out)]
            p = os.path.join(d, hashlib.sha1((h0 + repr(q)).encode()).hexdigest())
            if os.path.exists(p):
                return pickle.load(open(p, 'rb'))
            r = fn(*a)
            os.makedirs(d, exist_ok=True)
            pickle.dump(r, open(p + '.tmp', 'wb'), 4); os.replace(p + '.tmp', p)
            return r
        return f
    return dec


SEW = ('siatka.py', 'tailor.py', 'szata.py', 'body.py', 'kosci.py', '../../../engine/tools/cloth/kx_cloth.c', '../../../engine/tools/cloth/kx_cloth.py')


def cien(o, b):
    """zacienienie zagłębień; ręce liczone osobno: cień dłoni wypalony na biodrze zostałby tam, gdy ręka się ruszy"""
    m = merged(o, b.P, tris(canon()['F']))
    palm = np.isin(o.b1, [HAND_L, HAND_R, *kosci.HALF_HAND]) | (o.b1 >= kosci.FING_L)
    arm = palm | np.isin(o.b1, [FORE_L, FORE_R]) | (np.isin(o.b1, [ARM_L, ARM_R]) & (o.P[:, 1] < b.piv[ARM_L][1] - 0.05))
    va = np.r_[arm, np.zeros(len(m.vertices) - len(arm), bool)][m.faces]
    A = trimesh.Trimesh(m.vertices, m.faces[va.any(1)], process=False)
    B = trimesh.Trimesh(m.vertices, m.faces[~va.all(1)], process=False)
    k = np.ones(len(o.P))
    # start promieni nad naszywkami: punkt pod guzikiem czy klapą nie robi ciemnej plamy na sąsiednim materiale
    k[~arm] = ao(o.P[~arm], o.N[~arm], B, off=0.0085)
    k[arm] = ao(o.P[arm], o.N[arm], A, off=0.0060)
    k = np.where(palm, 0.45 + 0.55 * k, k)
    k = np.where(o.fab == F_SKIN, 0.40 + 0.60 * k, k)  # goła skóra: cień pachy i pleców to półcień, nie smuga brudu
    k = np.where(o.P[:, 1] > b.piv[NECK][1] - 0.03, np.maximum(k, 0.50), k)
    k = np.where(o.slot == T.SHIRT, 0.62 + 0.38 * k, k)  # jasne płótno samo się doświetla: pod rogiem kołnierzyka jest półcień, nie dziura
    o.sh = o.sh * k


@kept((*SEW, 'szafa.py'))
def job_szafa(bd):
    """wszystkie części szafy dla budowy bd i to, co która zasłania"""
    b = Body(**BODY[bd]); b.build = bd
    cz = szafa.uszyj(b, lambda o, info: add_skin(o, b, info))
    for c in cz.values():
        cien(c.st[0], b)
    pary = {}
    for w in cz:
        for z in cz:
            if szafa.zaslania(w, z):
                u = szafa.uklad(w, z)
                F, sh, _ = szafa.para(cz[w].at(u), cz[z].at(0), cz[w].wolne, b.piv, 0.007 if w == 'kam' else 0.010, cz[w].ark, w.startswith('mar') and z.startswith('plaszcz'))
                if any(f.any() for f in F) or sh.min() < 0.97:
                    pary[w, z] = F, np.where(cz[w].st[0].slot == T.SHIRT, 0.62 + 0.38 * sh, sh)
    return (cz, pary), b.piv


def szafa_bytes(sz, piv):
    """format opisany w src/human.c (rd_szafa)"""
    cz, pary = sz
    nr = {n: i for i, n in enumerate(cz)}
    b = struct.pack('<I', len(cz))
    ords = {}
    for n, c in cz.items():
        o = c.st[0]
        q = ords[n] = part_order(o)
        b += struct.pack('<12s4B', n.encode(), szafa.CZESCI[n][0], szafa.CZESCI[n][1], len(c.st), szafa.uklad(None, n)) + part_bytes(o, szafa.warstwy(n, c, piv))
        for u in range(1, len(c.st)):
            zas = [p for (w, z), p in pary.items() if w == n and szafa.uklad(w, z) == u]
            m = np.zeros(len(o.P), bool)  # układ zapisany tylko tam, gdzie coś widać
            for p in zas:
                for f, h in zip(o.F, p[0]):
                    m[f[~h]] = True
            s = c.st[u]
            dp = np.round(s.P * Q) - np.round(o.P * Q); dn = np.round(np.nan_to_num(s.N) * 127) - np.round(np.nan_to_num(o.N) * 127)
            b += put16((dp * m[:, None])[q]) + put16((dn * m[:, None])[q])
    b += struct.pack('<I', len(pary))
    for (w, z), (F, sh) in pary.items():
        b += struct.pack('<2B', nr[w], nr[z])
        for h in F:
            b += np.packbits(h, bitorder='little').tobytes()
        b += put8(np.round(np.clip(sh, 0, 1) * 31)[ords[w]] * 8 + 7)
    return b


@kept(SEW)
def job_outfit(a):
    """strój: szycie + zacienienie zagłębień (z neutralną głową)"""
    b = Body(**BODY[a['body']]); b.build = a['body']
    fn, kw = a['fit']
    o = one_outfit(fit_key(a), b, fn, kw)
    cien(o, b)
    return o, b.piv


@kept(('siatka.py', 'heads.py', 'tailor.py', 'body.py', 'skin.py', 'kosci.py'))
def job_char(name, a, o):
    c = canon()
    idx, T_ = c['idx'], tris(c['F'])
    cls = Body(**BODY[a['body']])
    look = dict(sex=a['sex'], old=a['old'], weight=a['weight'], race=a.get('race'), amp=a.get('amp', 0.38), man=a.get('man', 1.0), detail=a.get('detail', {}), headscale=a.get('headscale', 1.0))
    fn, kw = (None, {}) if isinstance(a['fit'], str) else a['fit']
    look['pod'] = fn is not T.bare and kw.get('style') != 'evening'  # tak samo jak w add_skin
    h = Head(cls, a.get('like', name), look)
    h.eyes(a['iris']); h.teeth()
    fem = a['sex'] < 0.5
    glam = fem and a['face'] in (K1, K5, K6)
    h.lashes(up=1.0 if glam else 0.75 if fem else 0.40 if a['old'] < 0.8 else 0.25, low=0.6 if glam else 0.35 if fem else 0.15)
    if a.get('brow3d'):  # brwi maluje skóra; bryła zostaje dla wyjątkowo krzaczastych
        h.brows(bushy={3: 1.2, 4: 1.3, 9: 1.2}.get(a['face'], 1.0) * (0.8 if glam else 1.0), female=fem)
    hat = a['hat']
    under = hat is not None
    if a['hair'] in ('men', 'old', 'bald', 'peak'):
        h.hair_men(a['hair'], under_hat=under, part=0.020 if a.get('part') else None, sweep=0.35 if a.get('part') else 0.0, top=0.0055 if a['hair'] == 'old' else 0.0075)
    elif a['hair']:
        h.hair_women(a['hair'], under_hat=under)
    if a.get('must'):
        h.mustache(a['must'])
    if a.get('beard'):
        h.beard()
    if a.get('glasses'):
        h.glasses()
    if a.get('cigar'):
        h.cigar()
    if a.get('ear'):
        h.earrings()
    if hat:
        h.hat('cap' if hat == 'navy' else hat, a.get('tilt', (0.0, 0.0)), navy=hat == 'navy')
    h.o.done()
    full = trimesh.Trimesh(np.r_[h.o.P, h.P, o.P], np.r_[h.o.F[0], T_ + len(h.o.P), o.F[0] + len(h.o.P) + len(h.P)], process=False)
    w = ao(h.o.P, h.o.N, full, 32)
    w = np.where(h.o.fab == T.F_HAIR, 0.70 + 0.30 * w, w)  # luźne pasmo tuż nad drugim nie robi czarnej kropki
    h.o.sh = h.o.sh * np.where(h.o.fab == F_EYE, np.clip(0.55 + 0.45 * w, 0, 1), w)
    sh = ao(h.P[idx], h.N[idx], full, 40)
    nb, gl = zaglebienia(h.P[idx], h.N[idx], full)
    luz = ~np.isin(idx, c['ring'])  # przy szwie normalne zostają wspólne z tułowiem
    h.N[idx[luz]] = nb[luz]; sh = sh * (1 - 0.45 * gl * luz)
    sk = np.flatnonzero(o.fab == F_SKIN)  # przy szwie szyi to samo zacienienie co na ciele
    if len(sk):
        q = T.smooth(c['ycut'] + 0.026, c['ycut'] + 0.006, c['P'][idx, 1])
        d, j = cKDTree(o.P[sk]).query(h.P[idx])
        q = np.maximum(q, np.isin(idx, c['ring'])) * (d < 0.012)
        sh = sh * (1 - q) + o.sh[sk][j] * q
    return h, sh[c['rep']]


def szafy_bytes(sz):
    return struct.pack('<I', len(SZAFY)) + b''.join(struct.pack('<8s', bd.encode()) + sz[bd][1].astype('<f4').tobytes() + szafa_bytes(*sz[bd]) for bd in SZAFY)


def sama_szafa(budowy):
    """`people.py szafa [m1 ...]`: szybka podmiana samych ubrań w gotowym pliku (głowy bez zmian), do prób kroju"""
    from concurrent.futures import ProcessPoolExecutor
    C = os.environ['KX_CACHE']
    a, z = pickle.load(open(C + '/ludzie_reszta.pkl', 'rb'))
    with ProcessPoolExecutor(4) as ex:
        n = [bd for bd in SZAFY if not budowy or bd in budowy]
        sz = dict(zip(n, ex.map(job_szafa, n)))
    for bd in SZAFY:
        if bd in sz:
            pickle.dump(sz[bd], open(f'{C}/szafa_{bd}.pkl', 'wb'))
        else:
            sz[bd] = pickle.load(open(f'{C}/szafa_{bd}.pkl', 'rb'))
    b = a + szafy_bytes(sz) + z
    open('../../assets/people/ludzie.bin', 'wb').write(struct.pack('<I', len(b)) + zlib.compress(b, 1))


def main(only=None):
    from concurrent.futures import ProcessPoolExecutor
    t0 = time.time()
    c = canon()
    idx = c['idx']
    inv = np.full(19158, -1); inv[idx] = np.arange(len(idx))
    Th = inv[tris(c['F'])]
    HP = c['P'][idx]
    z, na = rzadki()
    Hl = [rozetnij(f) for f in (Th, decimate(HP, Th, 1360, inv[c['ring']]), decimate(HP, zlep(Th, inv[z], inv[na]), 290, np.unique(inv[na])))]
    ring, idx = inv[c['ring']], c['hidx']
    jawtop = c['b'].top2(idx)
    cast = {n: a for n, a in {**CAST, **residents()}.items() if not only or n in only}
    keys = {}
    for a in cast.values():
        keys.setdefault(fit_key(a), a)
    for bd, ft in ([] if only else EXTRA_FITS):
        a = dict(body=bd, fit=ft)
        keys.setdefault(fit_key(a), a)
    kl = [k for k in keys if '=' not in k]          # stroje szyte w całości
    zl = [k for k in keys if '=' in k]              # zestawy z szafy: gra złoży je sama
    with ProcessPoolExecutor(4) as ex:
        sz = {bd: ex.submit(job_szafa, bd) for bd in SZAFY}
        res = list(ex.map(job_outfit, [keys[k] for k in kl]))
        sz = {bd: f.result() for bd, f in sz.items()}
        outs = [(k, piv, o) for k, (o, piv) in zip(kl, res)]
        cale = {k: o for k, _, o in outs}
        cale.update((k, szafa.zloz(sz[k.split('=')[0]][0], k.split('=')[1])) for k in zl)
        names = list(cast)
        fo = [kl.index(k) if k in kl else 0x10000 + zl.index(k) for k in (fit_key(cast[n]) for n in names)]
        heads = list(ex.map(job_char, names, [cast[n] for n in names], [cale[fit_key(cast[n])] for n in names], chunksize=3))
    chars = [(n, i, h, sh, cast[n]) for n, i, (h, sh) in zip(names, fo, heads)]
    b = bytearray(b'LUD1')
    b += struct.pack('<III', len(idx), len(outs), len(chars))
    uv = head_uv(c['P'][idx]); uv[c['dup'], 0] = 1; uv[len(c['idx']):, 0] = 0
    b += put16(np.round(uv * 16384)) + put8(jawtop[0]) + put8(jawtop[1]) + put8(np.round(jawtop[2] * 255))
    for f in Hl:
        b += struct.pack('<I', f.size) + put16(f.ravel())
    b += struct.pack('<I', len(ring)) + put16(ring)  # pierścień szyi: gra bierze stąd barwę i normalną skóry tułowia
    for key, piv, o in outs:
        b += struct.pack('<48s', key.encode()[:47]) + piv.astype('<f4').tobytes() + part_bytes(o, outfit_layers(keys[key]['fit'][0].__name__, o, piv))
    i0 = len(b)
    b += szafy_bytes(sz)
    i1 = len(b)
    b += struct.pack('<I', len(zl)) + b''.join(struct.pack('<64s', k.encode()[:63]) for k in zl)
    for name, k, h, sh, a in chars:
        b += struct.pack('<24sII', name.encode(), k, a['face']) + h.piv.astype('<f4').tobytes()
        b += put16(np.round(h.P[idx] * Q)) + put8(np.round(h.N[idx] * 127)) + put8(np.round(sh * 255)) + part_bytes(h.o, head_layers(h.o, h.piv))
    # dłonie: stawy, osie i zakresy dla każdej budowy ciała (układ chwytu)
    b += struct.pack('<I', len(BODY))
    for k in BODY:
        b += struct.pack('<8s', k.encode()) + kosci.rig_bytes(k)
    if os.environ.get('KX_CACHE'):
        pickle.dump((bytes(b[:i0]), bytes(b[i1:])), open(os.environ['KX_CACHE'] + '/ludzie_reszta.pkl', 'wb'))
    z = zlib.compress(bytes(b), 9)
    open('../../assets/people/ludzie.bin', 'wb').write(struct.pack('<I', len(b)) + z)
    tr = [sum(len(f) for f in o.F[0:1]) for _, _, o in outs]
    print(f'{len(chars)} postaci, {len(outs)} strojów w całości, {len(zl)} zestawów z szafy, {len(b)/1e6:.1f} MB -> {len(z)/1e6:.2f} MB, trójkąty stroju {min(tr)}..{max(tr)}, {time.time()-t0:.0f} s')
    return outs, chars


if __name__ == '__main__':
    sama_szafa(sys.argv[2:]) if sys.argv[1:2] == ['szafa'] else main(set(sys.argv[1:]) or None)
