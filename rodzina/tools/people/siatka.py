"""upraszczanie siatek: trzy poziomy szczegółu na jednym buforze wierzchołków"""
import fast_simplification
import numpy as np
from scipy.spatial import cKDTree


def _z_blokada(P, F, n, keep):
    """jak decimate, ale wierzchołki keep zostają na miejscu razem ze ścianami, które ich dotykają: dwie siatki uproszczone osobno dalej schodzą się co do punktu"""
    import pymeshlab
    ruch = ~np.isin(F, keep).any(1)
    u, g = np.unique(F, return_inverse=True); g = g.reshape(-1, 3)
    m = pymeshlab.MeshSet()
    m.add_mesh(pymeshlab.Mesh(P[u].astype(np.float64), g.astype(np.int32), f_scalar_array=ruch.astype(np.float64)))
    m.compute_selection_by_condition_per_face(condselect='fq > 0.5')
    m.meshing_decimation_quadric_edge_collapse(targetfacenum=max(4, n - int((~ruch).sum())), selected=True, optimalplacement=False, preservenormal=True, qualitythr=0.3, autoclean=False)
    q = m.current_mesh(); d, j = cKDTree(P[u]).query(q.vertex_matrix())
    assert d.max() < 1e-7
    i = u[j[q.face_matrix()]]
    i = i[(i[:, 0] != i[:, 1]) & (i[:, 1] != i[:, 2]) & (i[:, 0] != i[:, 2])]
    return np.unique(i, axis=0)


def zlep(F, z, na):
    """ściany po sklejeniu wierzchołków z -> na (rzadszy pierścień na dalekim poziomie szczegółu)"""
    m = np.arange(max(F.max(), z.max()) + 1); m[z] = na; i = m[F]
    return i[(i[:, 0] != i[:, 1]) & (i[:, 1] != i[:, 2]) & (i[:, 0] != i[:, 2])]


def decimate(P, F, n, keep=None):
    """uproszczenie do ok. n trójkątów na TYCH SAMYCH wierzchołkach (poziomy szczegółu dzielą jeden bufor); keep: punkty nie do ruszenia"""
    if len(F) <= n:
        return F
    if keep is not None and len(keep):
        return _z_blokada(P, F, n, keep)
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
