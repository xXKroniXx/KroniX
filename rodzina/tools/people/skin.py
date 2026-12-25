"""Skóra, oczy i włosy: tekstury malowane na pozycjach 3D wzorcowej głowy (układ UV z heads.head_uv)."""
import numpy as np
import trimesh
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates

from body import base
from heads import canon, eye_rim, hair_region, head_uv, tris
from tailor import gauss, smooth

N = 512
rng = np.random.default_rng(1932)


def raster():
    """pozycja 3D (głowa wzorcowa) dla każdego teksela; przy nakładaniu wygrywa warstwa zewnętrzna"""
    c = canon()
    P = c['P']
    uv = head_uv(P)
    T = tris(c['F'])
    T = T[(np.ptp(uv[T][..., 0], axis=1) < 0.3)]  # bez trójkątów przechodzących przez szew z tyłu
    r = np.hypot(P[:, 0], P[:, 2] - 0.012)
    V = np.c_[uv[:, 0], uv[:, 1], r]
    m = trimesh.Trimesh(V, T, process=False)
    g = (np.arange(N) + 0.5) / N
    X, Y = np.meshgrid(g, g)
    o = np.c_[X.ravel(), Y.ravel(), np.full(N * N, 1.0)]
    loc, ray, tri = m.ray.intersects_location(o, np.tile([0, 0, -1.0], (N * N, 1)), multiple_hits=False)
    b = trimesh.triangles.points_to_barycentric(m.triangles[tri], loc)
    pos = np.zeros((N * N, 3)); ok = np.zeros(N * N, bool)
    pos[ray] = (P[T[tri]] * b[..., None]).sum(1); ok[ray] = True
    pos, ok = pos.reshape(N, N, 3), ok.reshape(N, N)
    e = np.zeros(N * N)
    e[ray] = (c['ear'][T[tri]] * b).sum(1)
    i = distance_transform_edt(~ok, return_distances=False, return_indices=True)
    global EAR
    EAR = gaussian_filter(e.reshape(N, N)[i[0], i[1]], 1.0)
    return pos[i[0], i[1]]


def fnoise(s, seed, wrap=True):
    r = np.random.default_rng(seed)
    a = gaussian_filter(r.normal(size=(N, N)), s, mode='wrap' if wrap else 'nearest')
    return a / a.std()


def pores(seed, dens=1.0):
    """wysokość mikrorzeźby: pory i krzyżujące się linie skóry"""
    a = -np.clip(fnoise(1.1, seed) - 0.9, 0, 3) * 0.9 * dens
    b = np.minimum(np.abs(fnoise(2.2, seed + 1)), 0.6) * 0.5
    return a + b + fnoise(0.7, seed + 2) * 0.12


def normal_map(h, k):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k
    n = np.dstack([-gx, gy, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def save(name, col, h, k, alpha=None):
    """kolor + normalna w RG; B = 1 - alfa (w skórze alfa to pokrycie włosem, barwione w shaderze)"""
    d = '../../assets/people/'
    n = normal_map(h, k)
    n[..., 2] = 1 - (0 if alpha is None else alpha)
    Image.fromarray((np.clip(col, 0, 1) * 255 + 0.5).astype(np.uint8)).save(d + name + '_c.jpg', quality=88, subsampling=0)
    Image.fromarray((np.clip(n, 0, 1) * 255 + 0.5).astype(np.uint8)).save(d + name + '_n.jpg', quality=86, subsampling=0)


BASE = np.array([0.860, 0.762, 0.700])  # sRGB; gra mnoży przez odcień postaci


EAR = None


def strokes(px, py, ang, long_, short_, seed):
    """szum wyciągnięty wzdłuż kierunku ang: pojedyncze włoski"""
    t = fnoise(1.0, seed)
    u = (px * np.cos(ang) + py * np.sin(ang)) / long_
    v = (-px * np.sin(ang) + py * np.cos(ang)) / short_
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    fu, fv = u - i, v - j
    g = lambda a, b: t[a % N, b % N]
    r = (g(j, i) * (1 - fu) + g(j, i + 1) * fu) * (1 - fv) + (g(j + 1, i) * (1 - fu) + g(j + 1, i + 1) * fu) * fv
    return r / r.std()


def face(name, Q, hline='men', bushy=1.0, stubble=0.0, age=0.3, makeup=0.0, female=False, freckles=0.0, seed=1):
    ye = canon()['ye']
    x, y, z = np.abs(Q[..., 0]), Q[..., 1] - ye, Q[..., 2]
    sx = Q[..., 0]
    a = np.abs(np.arctan2(Q[..., 0], Q[..., 2] - 0.012))
    front = smooth(0.0, 0.03, z)
    col = np.tile(BASE, (N, N, 1))
    mul = lambda m, c: col.__imul__(1 + m[..., None] * (np.array(c) - 1))
    # plamistość: ukrwienie, piegi, różne partie twarzy
    mul(np.clip(0.5 + 0.22 * fnoise(11, seed), 0, 1), [1.0, 0.982, 0.972])
    mul(np.clip(0.5 + 0.25 * fnoise(3, seed + 9), 0, 1), [0.992, 0.978, 0.970])
    mul(np.clip(fnoise(0.7, seed + 12) - 0.9, 0, 1) * front, [0.972, 0.965, 0.960])  # pory i drobne przebarwienia
    blush = gauss(np.hypot(x - 0.031, (y + 0.017) * 1.15), 0.017) * front
    nose = gauss(np.hypot(x * 1.2, y + 0.020), 0.010) * smooth(0.075, 0.085, z)
    mul(blush, [1.0, 0.968 - 0.035 * makeup, 0.962 - 0.025 * makeup])
    mul(nose, [1.0, 0.965, 0.957])
    mul(gauss(np.hypot(x, y + 0.055), 0.010) * front, [1.0, 0.975, 0.97])
    ear = np.clip(EAR * 1.3, 0, 1)
    mul(ear, [1.0, 0.972, 0.965])
    mul(smooth(0.022, 0.038, y) * front, [1.0, 0.985, 0.95])
    # odległość od brzegu powiek, zmierzona na siatce (ujemna w szparze oka)
    ec, eg, ed_, _ = eye_rim()
    ex, ey = x - ec[0], Q[..., 1] - ec[1]
    rim = map_coordinates(ed_, [(ey - eg[0]) / (eg[1] - eg[0]), (ex - eg[0]) / (eg[1] - eg[0])], order=1, mode='nearest')
    rim = np.where((np.maximum(np.abs(ex), np.abs(ey)) < eg[-1]) & (z > 0.055), rim, 1.0)
    upl = smooth(-0.0032, -0.0008, ey + 0.10 * ex)  # powieka górna
    mul(gauss(rim, 0.0062) * front * (rim < 0.5), [0.965 - 0.04 * age, 0.950 - 0.05 * age, 0.945 - 0.04 * age])  # oczodół
    bag = gauss(rim - 0.0052, 0.0026) * (1 - upl) * front
    mul(bag * (0.18 + age * 0.55), [0.90, 0.87, 0.875])
    # usta: łuk Kupidyna, wypełnienie, linia zwarcia
    ym = -0.0372
    hw = 0.0165
    t = np.clip(x / hw, 0, 1.2)
    upy = ym + 0.0052 * np.sqrt(np.clip(1 - t ** 2.2, 0, 1)) - 0.0010 * gauss(x, 0.0022) - 0.0004
    loy = ym - 0.0066 * np.sqrt(np.clip(1 - t ** 2.0, 0, 1))
    lip = smooth(-0.0010, 0.0016, np.minimum(upy - y, y - loy)) * front * (t < 1.0)
    lc = np.array([0.900, 0.845, 0.835]) if not female else np.array([0.92, 0.755, 0.75])
    if makeup > 0:
        lc = lc * (1 - makeup) + np.array([0.80, 0.44, 0.44]) * makeup
    mul(lip, lc)
    line = gauss(y - ym - 0.0002 * (t ** 2), 0.0006) * smooth(1.06, 0.85, t) * front
    mul(line, [0.45, 0.30, 0.29])
    # brzeg powieki i rzęsy
    mul(smooth(0.0002, -0.0004, rim), [0.96, 0.82, 0.79])  # wilgotny, różowy brzeg
    lash = gauss(rim - 0.00035, 0.00042 + 0.00022 * max(makeup, 0.4 * female)) * smooth(-0.0042, 0.0, ex + 0.0008 * upl)
    mul(lash * (0.34 + 0.66 * upl) * (0.62 + 0.38 * max(makeup, 0.4 * female)), [0.20, 0.15, 0.13])
    crease = gauss(rim - 0.0031 - 0.0004 * np.cos(ex * 250), 0.00055) * upl * front  # załamek powieki
    mul(crease * (0.55 + 0.35 * age), [0.74, 0.62, 0.59])
    if makeup > 0:  # cień do powiek do załamka
        mul(smooth(0.0052, 0.0012, rim) * upl * front * makeup, [0.80, 0.72, 0.75])
    h = pores(seed + 20, 0.55 if female else 0.85) * (0.75 + 0.25 * front) * (1 - 0.6 * lip) * (1 - 0.7 * smooth(0.005, 0.002, rim)) - crease * 1.6
    h = h + lip * np.sin(sx * 5200 + 2 * fnoise(6, seed + 5)) * 0.35
    # zmarszczki: czoło, lwia, kurze łapki, bruzdy nosowo-wargowe, szyja
    w = np.zeros((N, N))
    wob = 0.0007 * fnoise(30, seed + 30)
    brk = np.clip(0.75 + 0.35 * fnoise(12, seed + 31), 0.2, 1.2)
    for i, yy in enumerate((0.0225, 0.0262, 0.0300, 0.0338, 0.0372)):
        w += gauss(y - yy - wob * (1 + i % 3) - 0.0011 * np.cos(sx * 80 + 0.7 * i), 0.00055) * smooth(0.034 - 0.003 * (i % 2), 0.018, x) * front * brk * (0.7 + 0.3 * (i % 2))
    for s in (1, -1):
        w += 0.8 * gauss(sx - s * (0.0042 + 0.10 * np.clip(y - 0.009, 0, 1)), 0.0006) * smooth(0.005, 0.009, y) * smooth(0.021, 0.015, y) * front
    for k in range(4):  # kurze łapki
        an = -0.50 + k * 0.32
        dx, dy = x - 0.0262, y - 0.0002
        r = dx * np.cos(an) + dy * np.sin(an)
        w += 0.55 * gauss(-dx * np.sin(an) + dy * np.cos(an), 0.00042) * smooth(0.0005, 0.0025, r) * smooth(0.0095, 0.0040, r)
    nx = 0.0128 + 0.40 * np.clip(-0.0205 - y, 0, 0.03)  # bruzda nosowo-wargowa
    nl = gauss(x - nx, 0.0011) * smooth(-0.044, -0.036, y) * smooth(-0.0190, -0.0235, y) * front
    w += 1.3 * nl
    for k in range(2):
        w += 0.55 * gauss(rim - 0.0046 - 0.0016 * k, 0.00042) * (1 - upl) * smooth(0.028, 0.022, x) * front
    neck = smooth(-0.060, -0.066, y)
    for yy in (-0.072, -0.080, -0.088):
        w += 0.8 * gauss(y - yy - 0.004 * x / 0.04 - wob, 0.0005) * neck
    k_age = np.clip((age - 0.15) * 1.25, 0.08, 1)
    h = h - gaussian_filter(w, 0.8) * 2.6 * k_age
    mul(gaussian_filter(np.clip(w, 0, 1), 1.0) * k_age * 0.6, [0.86, 0.78, 0.76])
    mul(gauss(x - nx, 0.0030) * smooth(-0.046, -0.036, y) * smooth(-0.0190, -0.0250, y) * front * (0.25 + 0.4 * age), [0.90, 0.83, 0.82])
    if age > 0.6:  # plamy starcze
        sp = smooth(2.1, 2.9, fnoise(2.4, seed + 50)) * (0.4 + 0.6 * smooth(0.02, 0.035, y))
        mul(sp * 0.6, [0.84, 0.74, 0.66])
    if freckles:
        sp = smooth(1.5, 2.6, fnoise(1.1, seed + 60)) * gauss(np.hypot(x * 0.8, y + 0.010), 0.030) * front
        mul(sp * freckles, [0.86, 0.74, 0.66])
    # zarost: sinawy cień i kropki włosów
    if stubble > 0:
        top = np.interp(a, [0, 0.22, 0.42, 0.75, 1.05, 1.22], [-0.0255, -0.0260, -0.031, -0.030, -0.016, -0.006])
        bot = np.interp(a, [0, 0.6, 1.1, 1.3], [-0.078, -0.074, -0.060, -0.030])
        m = smooth(-0.001, 0.007, top - y) * smooth(-0.002, 0.010, y - bot) * smooth(1.30, 1.18, a) * (1 - lip)
        m = m * (1 - 0.55 * gauss(np.hypot((x - 0.024), (y + 0.034)), 0.007))
        mul(m * min(1, stubble * 0.9), [0.80, 0.815, 0.835])
        dots = smooth(0.4, 1.6, fnoise(0.55, seed + 70)) * m
        h = h + dots * 0.5 * stubble
    # brwi: łuk z pojedynczych włosków; linia włosów: rzednące korzonki pod fryzurą
    X, Y = [0.0060, 0.0110, 0.0185, 0.0240, 0.0290], [0.0098, 0.0112, 0.0132, 0.0126, 0.0098]
    W = [0.0026, 0.0028, 0.0024, 0.0017, 0.0005]
    if female:
        Y, W = [0.0110, 0.0128, 0.0150, 0.0145, 0.0112], [0.0013, 0.0015, 0.0013, 0.0010, 0.0004]
    bw = np.interp(x, X, W) * bushy
    d = 1 - np.abs(y - np.interp(x, X, Y)) / np.maximum(bw, 1e-5)
    d = np.minimum(d, np.minimum((x - 0.0042) / 0.0042, (0.0305 - x) / 0.0035))
    st = strokes(x, y, np.interp(x, [0.006, 0.014, 0.03], [1.15, 0.45, -0.35]), 0.0034, 0.00042, seed + 80)
    hairm = np.maximum(smooth(0.0, 0.95, d + 0.16 * st), 0.66 * smooth(0.0, 0.8, d)) * smooth(-0.35, 0.15, d) * front * 0.80
    s_ = hair_region(hline)(Q.reshape(-1, 3)).reshape(N, N)
    st2 = strokes(sx, Q[..., 1] + 0.4 * z, 1.45, 0.0030, 0.00035, seed + 90)
    root = smooth(-0.0018, 0.0052, s_ + 0.0014 * st2) * (1 - 0.8 * ear)
    hairm = np.maximum(hairm, root * 0.95)
    if stubble > 0:
        hairm = np.maximum(hairm, dots * min(1, stubble) * 0.62)
    # szyja i kark przechodzą w jednolitą skórę ciała
    f = smooth(-0.078, -0.092, y)[..., None]
    col[:] = col * (1 - f) + BASE * np.array([1.0, 0.965, 0.95]) * f
    save(name, col, h + hairm * 0.8, 0.40, hairm)


def body_skin():
    col = np.tile(BASE * np.array([1.0, 0.965, 0.95]), (N, N, 1))
    m = np.clip(0.5 + 0.2 * fnoise(14, 5), 0, 1)[..., None]
    col *= 1 + m * (np.array([1.0, 0.95, 0.93]) - 1)
    save('skora', col, pores(77, 1.0), 0.40)


def eyes():
    """cztery tęczówki (piwna, orzechowa, niebieska, szarozielona), rzut gałki od przodu"""
    H = N // 2
    g = (np.arange(H) + 0.5) / H * 2 - 1
    X, Y = np.meshgrid(g, g)
    X, Y = X * 1.064, Y * 1.064
    r, a = np.hypot(X, Y), np.arctan2(Y, X)
    out = np.zeros((N, N, 3)); hh = np.zeros((N, N))
    R = 0.50
    for k, (c0, c1, rim) in enumerate(((( .20, .11, .06), (.40, .24, .12), .35), ((.33, .24, .12), (.55, .42, .22), .4), ((.17, .23, .29), (.40, .48, .54), .4), ((.20, .23, .19), (.42, .44, .35), .4))):
        rr = np.random.default_rng(10 + k)
        sc = np.tile(np.array([0.80, 0.77, 0.745]), (H, H, 1))
        sc *= 1 - 0.28 * smooth(0.55, 1.0, r)[..., None] * np.array([0.6, 1.0, 1.05])
        ve = np.zeros((H, H))
        for _ in range(26):  # żyłki
            a0, w, q = rr.uniform(-np.pi, np.pi), rr.uniform(0.005, 0.011), rr.uniform(3, 9)
            da = (a - a0 - 0.10 * np.sin(r * q * 4 + a0 * 3) + np.pi) % (2 * np.pi) - np.pi
            ve += gauss(da * r, w) * smooth(0.60, 0.92, r) * rr.uniform(0.3, 1) * np.abs(np.cos(a0)) ** 0.5
        sc *= 1 - np.clip(ve, 0, 1)[..., None] * np.array([0.10, 0.38, 0.38])
        fib = sum(np.sin(a * f + p + 3 * np.sin(r * 9 + p)) for f, p in zip(rr.integers(18, 90, 14), rr.uniform(0, 6.28, 14))) / 14 * 2.2
        t = np.clip(r / R, 0, 1)
        ir = np.array(c0) + (np.array(c1) - np.array(c0)) * np.clip(0.5 + 0.5 * fib + 0.25 * np.cos(t * 9), 0, 1)[..., None]
        ir *= (1 - 0.75 * smooth(0.80, 1.0, t))[..., None] * (0.75 + 0.45 * gauss(t - 0.55, 0.25))[..., None]
        ir *= (1 + 0.35 * smooth(-0.1, 0.4, Y))[..., None]  # światło zbiera się w dolnej części tęczówki
        pu = smooth(0.36, 0.42, t)[..., None]
        ir = ir * pu + 0.012 * (1 - pu)
        m = smooth(R + 0.025, R - 0.015, r)[..., None]
        o = sc * (1 - m) + ir * m
        oy, ox = (k // 2) * H, (k % 2) * H
        out[oy:oy + H, ox:ox + H] = o
    save('oczy', out, hh, 0.0, 0.93)


def hair():
    """pasma wzdłuż osi v: jasność (mnoży kolor włosów), rowki w mapie normalnych, alfa = wysokość pasma (próg w shaderze rozcina brzeg na kosmyki)"""
    def st(s, k, seed, along=3):
        r = np.random.default_rng(seed)
        a = gaussian_filter(r.normal(size=(N, N)), (along, s), mode='wrap')
        a = a / a.std(0, keepdims=True).mean() * 0.35 + np.tile(gaussian_filter(r.normal(size=N), s, mode='wrap'), (N, 1)) / 1.0
        bend = gaussian_filter(r.normal(size=(N, N)), (70, 40), mode='wrap'); bend *= k / bend.std()
        ii = (np.arange(N)[None, :] + bend) % N
        i0 = ii.astype(int); f = ii - i0
        a = np.take_along_axis(a, i0 % N, 1) * (1 - f) + np.take_along_axis(a, (i0 + 1) % N, 1) * f
        return a / a.std()
    fine, mid, wide = st(0.8, 4, 3, 40), st(2.0, 5, 2, 60), st(5.5, 5, 1, 90)
    h = 0.85 * fine + 0.40 * mid + 0.10 * wide
    r = np.argsort(np.argsort(h.ravel())).reshape(N, N) / (N * N - 1.0)  # rozkład równomierny: próg = odsetek pasm
    v = 0.77 + 0.21 * r ** 0.8 + 0.018 * np.clip(mid, -2, 2)
    col = np.dstack([v, v * 0.99, v * 0.975])
    save('wlosy', col, h, 0.42, 0.04 + 0.92 * r)


if __name__ == '__main__':
    import os
    os.makedirs('../../assets/people', exist_ok=True)
    Q = raster()
    face('twarz_m1', Q, stubble=0.30, age=0.22, seed=1)
    face('twarz_m2', Q, stubble=0.85, age=0.50, bushy=1.15, seed=2)
    face('twarz_m3', Q, 'old', stubble=0.40, age=0.65, bushy=1.1, seed=3)
    face('twarz_m4', Q, 'old', stubble=0.25, age=1.0, bushy=1.35, seed=4)
    face('twarz_m5', Q, 'bald', stubble=0.45, age=0.85, bushy=1.2, seed=9)
    face('twarz_k1', Q, 'women', age=0.10, makeup=0.85, female=True, seed=5)
    face('twarz_k2', Q, 'women', age=0.40, makeup=0.30, female=True, seed=6)
    face('twarz_k3', Q, 'women', age=1.0, female=True, bushy=1.2, seed=7)
    face('twarz_d', Q, age=0.0, freckles=1.0, seed=8)
    body_skin(); eyes(); hair()
    ims = [Image.open('../../assets/people/' + n) for n in ('twarz_m1_c.jpg', 'twarz_m2_c.jpg', 'twarz_m4_c.jpg', 'twarz_k1_c.jpg', 'twarz_m4_n.jpg', 'oczy_c.jpg', 'wlosy_c.jpg', 'twarz_d_c.jpg')]
    o = Image.new('RGB', (N * 4, N * 2))
    for i, im in enumerate(ims):
        o.paste(im, (N * (i % 4), N * (i // 4)))
    import sys
    if len(sys.argv) > 1:
        o.save(sys.argv[1], quality=85)
