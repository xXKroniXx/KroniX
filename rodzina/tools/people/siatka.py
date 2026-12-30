"""upraszczanie siatek: trzy poziomy szczegółu na jednym buforze wierzchołków"""
import fast_simplification
import numpy as np
from scipy.spatial import cKDTree


def decimate(P, F, n):
    """uproszczenie do ok. n trójkątów na TYCH SAMYCH wierzchołkach (poziomy szczegółu dzielą jeden bufor)"""
    if len(F) <= n:
        return F
    P32, F32 = np.ascontiguousarray(P, np.float32), np.ascontiguousarray(F, np.int32)
    *_, c = fast_simplification.simplify(P32, F32, target_reduction=1 - n / len(F), agg=5, return_collapses=True)
    p, f, m = fast_simplification.replay_simplification(P32, F32, c)
    # nowy punkt zastępuje najbliższy z tych, które się w niego zwinęły: rękaw nigdy nie łapie punktu z boku tułowia, choć go dotyka
    k = np.flatnonzero((m >= 0) & (m < len(p)))
    k = k[np.lexsort((np.linalg.norm(P[k] - p[m[k]], axis=1), m[k]))]
    u, first = np.unique(m[k], return_index=True)
    to = np.full(len(p), -1); to[u] = k[first]
    lost = np.flatnonzero(to < 0)
    if len(lost):
        to[lost] = cKDTree(P).query(p[lost])[1]
    i = to[f]
    i = i[(i[:, 0] != i[:, 1]) & (i[:, 1] != i[:, 2]) & (i[:, 0] != i[:, 2])]
    return np.unique(i, axis=0)
