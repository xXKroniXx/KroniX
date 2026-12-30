"""Mimika: składowe wyrazu twarzy (kolejność KXF_* z engine/anim/kx_face.h) jako różnice wierzchołków wzorcowej głowy.
Źródło: cele expression/units z MakeHuman (CC0). Zapis: assets/people/miny.bin = u32 rozmiar, zlib("MIN1", u32 nV, u32 nCh, f32 skala, f32 skala_n, dane i16 różnicowo)."""
import struct
import sys
import zlib

import numpy as np

import body
from body import target
from heads import canon, tris
from people import put16
from tailor import vnormals

U = 'expression/units/caucasian/'
LR = lambda n: [('eye-left-' + n, 1), ('eye-right-' + n, 1)]
BR = lambda n, k=1: [('eyebrows-left-' + n, k), ('eyebrows-right-' + n, k)]
SHAPES = [
    LR('closure'), LR('opened-up'), LR('slit'), BR('down'), BR('extern-up'), BR('inner-up'), BR('up'),
    [('mouth-compression', 1)], [('mouth-corner-puller', 1)], [('mouth-depression', 1)], [('mouth-elevation', 1)], [('mouth-parling', 1)],
    [('mouth-pursing', 1)], [('mouth-protusion', 0.8)], [('mouth-retraction', 1)], [('mouth-upward-retraction', 1)], [('mouth-depression-retraction', 1)],
    [('nose-left-elevation', 1), ('nose-right-elevation', 1), ('nose-compression', 0.8)], [('nose-left-dilatation', 1), ('nose-right-dilatation', 1)],
    [('neck-platysma', 1)], [('mouth-open', 1)]]


def shapes():
    """(kształt, wierzchołek, 3): skóra głowy, a po niej rzęsy"""
    c = canon()
    i = np.r_[c['hidx'], c['lash']]
    return np.array([sum(k * target(U + n) for n, k in s)[i] for s in SHAPES]) * body.S


def main():
    c = canon()
    i = np.r_[c['hidx'], c['lash']]
    D = shapes()
    T = tris(c['F'])
    P = c['P']
    n0 = vnormals(P, T)[i]
    N = []
    for d in D:
        q = P.copy(); q[i] += d
        N.append(vnormals(q, T)[i] - n0)
    N = np.array(N)
    N[:, len(c['hidx']):] = 0  # rzęsy: normalna bez zmian
    N[:, np.isin(i, c['ring'])] = 0; D[:, np.isin(i, c['ring'])] = 0  # pierścień szyi należy też do tułowia, a on nie zna mimiki
    ps, ns = float(np.abs(D).max()), float(np.abs(N).max())
    a = np.concatenate([np.round(D / ps * 32767), np.round(N / ns * 32767)], 2)
    b = b'MIN1' + struct.pack('<IIff', len(i), len(D), ps, ns) + b''.join(put16(x) for x in a)
    z = zlib.compress(b, 9)
    open('../../assets/people/miny.bin', 'wb').write(struct.pack('<I', len(b)) + z)
    print(f'{len(D)} kształtów, {len(i)} wierzchołków (skóra {len(c["hidx"])}), zasięg {ps:.4f}, normalne {ns:.2f}, {len(z)/1e3:.0f} kB')


if __name__ == '__main__':
    main()
