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
    global EAR, BUV
    EAR = gaussian_filter(e.reshape(N, N)[i[0], i[1]], 1.0)
    F0, Fu, g_ = base()[2], base()[3], base()[4]  # uv skóry tułowia (jak w people.add_skin)
    m_ = np.full(19158, 0); m_[F0[g_ == 'body'].ravel()] = Fu[g_ == 'body'].ravel()
    bu = base()[1][m_] * 4
    q = np.zeros((N * N, 2)); q[ray] = (bu[T[tri]] * b[..., None]).sum(1)
    BUV = q.reshape(N, N, 2)[i[0], i[1]]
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


BASE = np.array([0.842, 0.712, 0.630])  # sRGB; gra mnoży przez odcień postaci
HEMO = np.array([0.035, 0.300, 0.255])  # krew pod skórą: pochłania zieleń i błękit
MELA = np.array([0.120, 0.215, 0.330])  # pigment


def tone(col, blood, pig):
    """barwa skóry z dwóch barwników (prawo Beera-Lamberta): dodatnie = więcej krwi / pigmentu"""
    return col * np.exp(-(blood[..., None] * HEMO + pig[..., None] * MELA))


EAR = BUV = None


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


SKIN_BODY = tone(BASE[None, None], np.full((1, 1), 0.13), np.full((1, 1), 0.05))[0, 0]


def brow_arc(female):
    """oś i pół szerokości brwi na głowie wzorcowej"""
    X = [0.0060, 0.0110, 0.0185, 0.0240, 0.0290]
    if female:
        return X, [0.0098, 0.0113, 0.0134, 0.0132, 0.0104], [0.0020, 0.0024, 0.0021, 0.0015, 0.0007]
    return [0.0072, 0.0120, 0.0185, 0.0245, 0.0308], [0.0103, 0.0113, 0.0126, 0.0124, 0.0098], [0.0029, 0.0033, 0.0031, 0.0025, 0.0011]  # męskie: gęste, prawie proste, nisko nad okiem


def face(name, Q, hline='men', bushy=1.0, stubble=0.0, age=0.3, makeup=0.0, female=False, freckles=0.0, seed=1, blood=0.0, tan=0.0, scar=None, moles=3, capil=0.0, pencil=False, soft=0.0):
    """blood: rumiana cera, tan: opalona, scar: 'policzek' / 'brew' / 'warga', capil: popękane naczynka na nosie i policzkach, soft: gładka, młoda cera i staranny, delikatny makijaż"""
    ye = canon()['ye']
    r_ = np.random.default_rng(seed * 7 + 3)
    x, y, z = np.abs(Q[..., 0]), Q[..., 1] - ye, Q[..., 2]
    sx = Q[..., 0]
    a = np.abs(np.arctan2(Q[..., 0], Q[..., 2] - 0.012))
    front = smooth(0.0, 0.03, z)
    col = np.tile(BASE, (N, N, 1))
    mul = lambda m, c: col.__imul__(1 + m[..., None] * (np.array(c) - 1))
    ear = np.clip(EAR * 1.3, 0, 1)
    # odległość od brzegu powiek, zmierzona na siatce (ujemna w szparze oka)
    ec, eg, ed_, _ = eye_rim()
    ex, ey = x - ec[0], Q[..., 1] - ec[1]
    rim = map_coordinates(ed_, [(ey - eg[0]) / (eg[1] - eg[0]), (ex - eg[0]) / (eg[1] - eg[0])], order=1, mode='nearest')
    rim = np.where((np.maximum(np.abs(ex), np.abs(ey)) < eg[-1]) & (z > 0.055), rim, 1.0)
    upl = smooth(-0.0032, -0.0008, ey + 0.10 * ex)  # powieka górna
    # usta: łuk Kupidyna, wypełnienie, linia zwarcia
    ym = -0.0372
    hw = 0.0165
    t = np.clip(x / hw, 0, 1.2)
    upy = ym + 0.0052 * np.sqrt(np.clip(1 - t ** 2.2, 0, 1)) - 0.0010 * gauss(x, 0.0022) - 0.0004
    loy = ym - 0.0066 * np.sqrt(np.clip(1 - t ** 2.0, 0, 1))
    sharp = 0.0016 if makeup > 0.5 else 0.0026
    lip = smooth(-0.0012, sharp, np.minimum(upy - y, y - loy) + (0.00010 if makeup > 0.5 else 0.0003) * fnoise(2.5, seed + 3)) * front * (t < 1.0)

    # ukrwienie i pigment: strefy twarzy i nieregularne plamy w kilku skalach
    big, mid, sml, fine = fnoise(26, seed), fnoise(9, seed + 1), fnoise(3.2, seed + 2), fnoise(1.1, seed + 4)
    cheek = gauss(np.hypot(x - 0.0305, (y + 0.0185) * 1.10), 0.0150) * front
    nose = gauss(np.hypot(x * 1.15, y + 0.021), 0.0095) * smooth(0.072, 0.085, z)
    chin = gauss(np.hypot(x, y + 0.056), 0.0100) * front
    wing = gauss(np.hypot(x - 0.0098, y + 0.0225), 0.0036) * front  # przy skrzydełkach nosa
    sock = gauss(rim, 0.0062) * front * (rim < 0.5)
    fore = smooth(0.016, 0.032, y) * front
    tri = gauss(np.hypot((x - 0.0165) * 0.9, (y + 0.0125) * 1.3), 0.0062) * front  # jaśniejszy trójkąt pod okiem
    hb = 0.10 + 0.040 * mid + 0.034 * sml + 0.035 * fine + 0.030 * big
    hb += (0.15 + 0.34 * blood) * cheek * (1 + 0.16 * sml) + (0.20 + 0.42 * blood) * nose + 0.09 * chin + 0.07 * wing + 0.22 * ear + 0.10 * sock + 0.06 * blood
    hb += 0.45 * gauss(y - 0.006, 0.006) * gauss(x, 0.006) * front * 0.5 - 0.20 * fore - 0.16 * tri
    pg = 0.022 * mid + 0.022 * big + 0.10 * fore + 0.20 * tan * (0.6 + 0.4 * front) + (0.20 + 0.30 * age) * sock + 0.10 * gauss(y + 0.046, 0.005) * gauss(x, 0.02) * front - 0.10 * tri * (1 - age)
    if female:
        hb = hb * 0.75; pg = pg * 0.75
    else:
        hb = 0.045 + hb * 0.62; pg = pg + 0.10 * front
    if makeup > 0:  # puder wyrównuje cerę, róż wraca na kości policzkowe
        hb = hb * (1 - 0.55 * makeup) + 0.62 * makeup * gauss(np.hypot((x - 0.034) * 0.75, (y + 0.0155) * 1.35 - (x - 0.034) * 0.35), 0.0115) * front
        pg = pg * (1 - 0.5 * makeup)
    if soft:
        hb = hb * (1 - 0.45 * soft) + 0.045 * soft; pg = pg * (1 - 0.55 * soft)
    if capil:  # pajączki naczyń: cienkie, kręte linie
        v = np.abs(fnoise(3.0, seed + 40) + 0.5 * fnoise(1.4, seed + 41))
        hb += capil * 1.5 * smooth(0.14, 0.02, v) * np.clip(nose * 1.3 + cheek * 0.8, 0, 1)
        hb += capil * 0.7 * nose
    pore = np.clip(fnoise(0.75, seed + 12) - 0.7, 0, 1.6)
    pz = np.clip(nose * 1.2 + cheek * 0.7 + 0.35 * fore + chin * 0.5, 0, 1)
    pg += pore * pz * (0.26 if not female else 0.12)
    col[:] = tone(col, hb, pg)
    col *= 1 + (0.012 * big + 0.008 * sml)[..., None] * front[..., None]
    # oczodół: sinawy cień, worki, wilgotne brzegi
    mul(sock * (1 - 0.8 * soft), [0.965 - 0.05 * age, 0.945 - 0.05 * age, 0.955 - 0.03 * age])
    bag = gauss(rim - 0.0052, 0.0026) * (1 - upl) * front
    mul(bag * (0.16 + age * 0.60) * (1 - soft), [0.87, 0.83, 0.86])
    inner = gauss(np.hypot(ex + 0.0078, ey + 0.0008), 0.0026) * front  # kącik przy nosie
    mul(inner, [0.95, 0.80, 0.79])
    # rzeźba twarzy: wypalony miękki cień pod łukiem brwiowym, kością policzkową, po bokach nosa i na skroniach; światło w grze jest zbyt równe, by go zrobić
    k_ = (0.40 if female else 1.0) * (1 - 0.6 * soft)
    hol = gauss((x - 0.0290) * np.cos(0.62) - (y + 0.0265) * np.sin(0.62), 0.0125) * gauss((x - 0.0290) * np.sin(0.62) + (y + 0.0265) * np.cos(0.62), 0.0058) * front  # zapadnięcie pod kością policzkową
    mul(hol * k_ * 0.50, [0.80, 0.74, 0.72])
    mul(gauss(np.hypot((x - 0.0335) * 0.9, (y + 0.0110) * 1.5), 0.0070) * front * k_ * 0.55, [1.07, 1.06, 1.05])  # światło na kości
    mul(gauss(x - 0.0088 - 0.10 * np.clip(-0.004 - y, 0, 1), 0.0024) * smooth(0.0045, -0.001, y) * smooth(-0.0215, -0.016, y) * front * k_ * 0.75, [0.84, 0.78, 0.76])  # boki nosa
    mul(gauss(x, 0.0026) * smooth(0.004, -0.001, y) * smooth(-0.021, -0.016, y) * front * k_ * 0.45, [1.07, 1.06, 1.05])  # grzbiet nosa
    mul(gauss(np.hypot((x - 0.0105) * 1.0, (y - 0.0050) * 1.0), 0.0048) * front * k_ * 0.85, [0.76, 0.69, 0.68])  # wewnętrzny kąt oczodołu
    mul(gauss(rim - 0.0036, 0.0030) * upl * front * k_ * 0.60, [0.80, 0.74, 0.73])  # cień pod łukiem brwiowym
    mul(smooth(0.030, 0.040, x) * smooth(0.002, 0.014, y) * smooth(0.040, 0.026, y) * front * k_ * 0.55, [0.88, 0.84, 0.82])  # skronie
    mul(smooth(-0.050, -0.066, y) * smooth(-0.092, -0.070, y) * smooth(1.45, 0.55, a) * k_ * 0.45, [0.80, 0.75, 0.73])  # pod żuchwą, gaśnie w stronę karku
    mul(gauss(np.hypot(x * 0.8, (y + 0.0475) * 1.7), 0.0055) * front * k_ * 0.55, [0.84, 0.79, 0.78])  # nad brodą
    # usta
    lc = np.array([0.900, 0.770, 0.745]) if not female else np.array([0.93, 0.665, 0.66])
    if makeup > 0:
        lc = lc * (1 - max(makeup, 0.9 * soft)) + np.array([0.70 - 0.02 * soft, 0.235 + 0.045 * soft, 0.255 + 0.075 * soft]) * max(makeup, 0.9 * soft)
    lstr = 0.5 + 0.5 * np.clip(fnoise(1.0, seed + 6) * 0.35 + np.sin(sx * 4300 + 1.8 * fnoise(5, seed + 5)) * 0.6, -1, 1)  # pionowe bruzdki
    mul(lip * (0.86 + 0.14 * lstr), lc)
    mul(lip * smooth(ym + 0.0004, ym + 0.0030, y), [0.93, 0.90, 0.90])  # górna warga leży w cieniu
    mul(lip * gauss(y - ym + 0.0030, 0.0016) * gauss(x, 0.008), [1.05, 1.05, 1.05])
    line = gauss(y - ym - 0.0002 * (t ** 2), 0.0006) * smooth(1.06, 0.85, t) * front
    mul(line, [0.42, 0.26, 0.25])
    mul(gauss(np.hypot(x - hw * 0.98, y - ym), 0.0016) * front, [0.80, 0.68, 0.66])
    mul(gauss(y - ym + 0.0092, 0.0020) * gauss(x, 0.0095) * front, [0.90, 0.86, 0.85])  # cień pod dolną wargą
    mul(gauss(np.hypot(x - 0.0050, (y + 0.0262) * 1.5), 0.0024) * front, [0.62, 0.48, 0.46])  # nozdrza
    mul(gauss(x - 0.0106 - 0.10 * (y + 0.021), 0.0011) * smooth(-0.0290, -0.0250, y) * smooth(-0.0165, -0.0215, y) * front, [0.95, 0.90, 0.89])  # skrzydełko
    # brzeg powieki i rzęsy
    mul(smooth(0.0002, -0.0004, rim), [0.95, 0.78, 0.76])
    lash = gauss(rim - 0.00035, 0.00045 + 0.00030 * max(makeup, 0.4 * female)) * smooth(-0.0042, 0.0, ex + 0.0008 * upl)
    mul(lash * (0.40 + 0.60 * upl) * (0.42 + 0.58 * max(makeup, 0.75 * female)), [0.16, 0.11, 0.09])
    crease = gauss(rim - 0.0031 - 0.0004 * np.cos(ex * 250), 0.00055) * upl * front  # załamek powieki
    mul(crease * (0.60 + 0.35 * age), [0.68, 0.55, 0.52])
    if makeup > 0:  # cień do powiek do załamka
        mul(smooth(0.0052, 0.0012, rim) * upl * front * makeup, [0.70, 0.60, 0.64])
    h = pores(seed + 20, 0.50 if female else 0.85) * (0.70 + 0.30 * front) * (1 - 0.6 * lip) * (1 - 0.7 * smooth(0.005, 0.002, rim)) - crease * 1.6 - pore * pz * 0.55
    h = h - lip * (1 - lstr) * 0.75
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
        w += 0.55 * gauss(-dx * np.sin(an) + dy * np.cos(an), 0.00042) * smooth(0.0005, 0.0025, r) * smooth(0.0095, 0.0040, r) * front
    nx = 0.0128 + 0.40 * np.clip(-0.0205 - y, 0, 0.03)  # bruzda nosowo-wargowa
    nl = gauss(x - nx, 0.0011) * smooth(-0.044, -0.036, y) * smooth(-0.0190, -0.0235, y) * front
    w += 1.3 * nl
    if age > 0.55:  # siateczka drobnych linii i linie marionetki
        w += 0.35 * age * smooth(0.10, 0.02, np.abs(fnoise(2.6, seed + 33))) * np.clip(cheek * 1.2 + sock + chin, 0, 1)
        w += 0.8 * gauss(x - 0.0190 - 0.10 * (y + 0.042), 0.0009) * smooth(-0.058, -0.052, y) * smooth(-0.039, -0.043, y) * front
        for k in range(5):  # zmarszczki nad górną wargą
            w += 0.35 * age * gauss(x - 0.0022 - 0.0028 * k - 0.05 * (y + 0.03), 0.00035) * smooth(-0.0335, -0.0315, y) * smooth(-0.0265, -0.0285, y) * front
    for k in range(2):
        w += 0.55 * gauss(rim - 0.0046 - 0.0016 * k, 0.00042) * (1 - upl) * smooth(0.028, 0.022, x) * front
    neck = smooth(-0.060, -0.066, y)
    for yy in (-0.072, -0.080, -0.088):
        w += 0.8 * gauss(y - yy - 0.004 * x / 0.04 - wob, 0.0005) * neck * smooth(1.25, 0.60, a) * np.clip(0.7 + 0.5 * brk, 0, 1)
    k_age = np.clip((age - 0.15) * 1.25, 0.08, 1)
    h = h - gaussian_filter(w, 0.8) * 2.6 * k_age
    mul(gaussian_filter(np.clip(w, 0, 1), 1.0) * k_age * 0.75, [0.80, 0.70, 0.68])
    mul(gauss(x - nx, 0.0030) * smooth(-0.046, -0.036, y) * smooth(-0.0190, -0.0250, y) * front * (0.22 + 0.4 * age), [0.90, 0.82, 0.81])
    if age > 0.6:  # plamy starcze
        sp = smooth(2.1, 2.9, fnoise(2.4, seed + 50)) * (0.4 + 0.6 * smooth(0.02, 0.035, y))
        mul(sp * 0.6, [0.84, 0.74, 0.66])
    if freckles:
        sp = smooth(1.5, 2.6, fnoise(1.1, seed + 60)) * np.clip(gauss(np.hypot(x * 0.8, y + 0.010), 0.024) + 0.25 * fore, 0, 1) * front
        mul(sp * freckles, [0.82, 0.68, 0.58])
    for _ in range(moles):  # pieprzyki
        mx, my, mr = r_.uniform(-0.040, 0.040), r_.uniform(-0.058, 0.034), r_.uniform(0.0004, 0.0008)
        q = np.hypot(sx - mx, y - my)
        if np.hypot(abs(mx) - ec[0], my) < 0.013 or (abs(mx) < 0.020 and abs(my - ym) < 0.010):
            continue
        mul(smooth(mr * 1.25, mr * 0.7, q) * front, [0.62, 0.48, 0.40]); h = h + 1.2 * smooth(mr * 1.6, 0, q) * front
    if scar:
        P0, P1 = {'policzek': ((0.0205, -0.0085), (0.0360, -0.0390)), 'brew': ((0.0135, 0.0245), (0.0225, 0.0030)), 'warga': ((-0.0075, -0.0270), (-0.0105, -0.0400))}[scar]
        d = np.array(P1) - P0; L = np.hypot(*d); d = d / L
        u, vv = (sx - P0[0]) * d[0] + (y - P0[1]) * d[1], -(sx - P0[0]) * d[1] + (y - P0[1]) * d[0]
        vv = vv + 0.0006 * np.sin(u * 420) + 0.00025 * fnoise(4, seed + 95)
        sc_ = gauss(vv, 0.00065 + 0.00035 * np.sin(np.clip(u / L, 0, 1) * np.pi)) * smooth(-0.001, 0.002, u) * smooth(L + 0.001, L - 0.002, u) * front
        mul(sc_ * 0.8, [1.07, 0.98, 0.98]); mul((gauss(vv, 0.0019) * smooth(-0.001, 0.002, u) * smooth(L + 0.001, L - 0.002, u) * front - sc_).clip(0, 1) * 0.5, [0.95, 0.76, 0.74])
        h = h + sc_ * 1.8 - gauss(np.abs(vv) - 0.0011, 0.0004) * smooth(-0.001, 0.002, u) * smooth(L + 0.001, L - 0.002, u) * front * 0.9
    else:
        sc_ = np.zeros((N, N))
    # zarost: sinawy cień i kropki włosów
    if stubble > 0:
        # góra policzka, bokobrody przy uchu, a niżej linia, która z żuchwy schodzi na szyję: wszędzie rzednie, nigdzie nie kończy się równo
        top = np.interp(a, [0, 0.22, 0.42, 0.75, 1.05, 1.22], [-0.0255, -0.0260, -0.031, -0.030, -0.018, -0.010])
        bot = np.interp(a, [0, 0.6, 1.0, 1.3], [-0.082, -0.078, -0.064, -0.040])
        wo = 0.0035 * big + 0.0020 * mid + 0.0016 * sml
        m = smooth(-0.002, 0.012, top - y + 0.4 * wo) * smooth(-0.004, 0.024, y - bot + wo) * smooth(1.42, 0.98, a + 14 * wo) * (1 - lip) * (1 - 0.9 * sc_)
        m = m * (1 - 0.55 * gauss(np.hypot((x - 0.024), (y + 0.034)), 0.007)) * np.clip(0.92 + 0.06 * mid + 0.04 * big, 0.6, 1.1)
        mul(m * min(1, stubble * 0.9), [0.78, 0.800, 0.825])
        dots = smooth(0.25, 1.4, fnoise(0.55, seed + 70)) * m
        h = h + dots * 0.5 * stubble
    # brwi: łuk z pojedynczych włosków; linia włosów: rzednące korzonki pod fryzurą
    X, Y, W = brow_arc(female)
    bw = np.interp(x, X, W) * bushy
    d = 1 - np.abs(y - np.interp(x, X, Y)) / np.maximum(bw, 1e-5)
    d = np.minimum(d, np.minimum((x - 0.0042) / (0.0042 if female else 0.0068), (X[-1] + 0.0015 - x) / 0.0040))
    st = strokes(x, y, np.interp(x, [0.006, 0.014, 0.03], [1.15, 0.45, -0.35]), 0.0034, 0.00042, seed + 80)
    hairm = np.maximum(smooth(0.0, 0.95, d + (0.16 if female else 0.11) * st), (0.66 if female else 0.78) * smooth(0.0, 0.8 if female else 0.60, d)) * smooth(-0.35, 0.15, d) * front * (0.97 if pencil else 0.86 if female else 0.96) * (1 - 0.85 * sc_)
    s_ = hair_region(hline)(Q.reshape(-1, 3)).reshape(N, N)
    st2 = strokes(sx, Q[..., 1] + 0.4 * z, 1.45, 0.0030, 0.00035, seed + 90)
    root = smooth(-0.0018, 0.0052, s_ + 0.0014 * st2) * (1 - 0.8 * ear)
    hairm = np.maximum(hairm, root * 0.95)
    if stubble > 0:
        hairm = np.maximum(hairm, dots * min(1, stubble) * 0.70)
    # szyja i kark przechodzą w jednolitą skórę ciała
    # szyja i kark przechodzą w skórę ciała: ta sama faktura w tym samym miejscu, co na tułowiu poniżej szwu
    f = smooth(-0.064, -0.084, y)
    bc, bh = body_tex()
    k = [(BUV[..., 1] * N * 1.8) % N, (BUV[..., 0] * N * 1.8) % N]
    bc = np.dstack([map_coordinates(bc[..., j], k, order=1, mode='wrap') for j in range(3)])
    col[:] = col * (1 - f[..., None]) + bc * f[..., None]
    h = h * (1 - 0.55 * f)
    save(name, col, h + hairm * 0.8, 0.40, hairm)


def wrinkles(Q):
    """zmarszczki, które robi mimika: RGBA = strefy (czoło, między brwiami, wokół oczu, wokół ust i nosa), normalne = rzeźba"""
    ye = canon()['ye']
    x, y, z, sx = np.abs(Q[..., 0]), Q[..., 1] - ye, Q[..., 2], Q[..., 0]
    front = smooth(0.0, 0.03, z)
    ec, eg, ed_, _ = eye_rim()
    ex, ey = x - ec[0], Q[..., 1] - ec[1]
    rim = map_coordinates(ed_, [(ey - eg[0]) / (eg[1] - eg[0]), (ex - eg[0]) / (eg[1] - eg[0])], order=1, mode='nearest')
    rim = np.where((np.maximum(np.abs(ex), np.abs(ey)) < eg[-1]) & (z > 0.055), rim, 1.0)
    upl = smooth(-0.0032, -0.0008, ey + 0.10 * ex)
    wob = 0.0008 * fnoise(26, 601)
    brk = np.clip(0.80 + 0.35 * fnoise(12, 602), 0.25, 1.2)
    w = np.zeros((N, N))
    for i, yy in enumerate((0.0190, 0.0228, 0.0268, 0.0308, 0.0345, 0.0378)):  # czoło
        w += gauss(y - yy - wob * (1 + 0.5 * (i % 3)) - 0.0014 * np.cos(sx * 85 + 0.5 * i), 0.00075) * smooth(0.036 - 0.004 * (i % 2), 0.020, x) * brk * (0.75 + 0.25 * (i % 2))
    for s in (1, -1):  # lwia zmarszczka
        w += 1.2 * gauss(sx - s * (0.0040 + 0.12 * np.clip(y - 0.008, 0, 1)), 0.0007) * smooth(0.002, 0.007, y) * smooth(0.0200, 0.0140, y)
        w += 0.6 * gauss(sx - s * (0.0072 + 0.25 * np.clip(y - 0.008, 0, 1)), 0.0007) * smooth(0.005, 0.009, y) * smooth(0.0175, 0.0125, y)
    for k in range(3):  # nasada nosa
        w += 0.7 * gauss(y - 0.0005 + 0.0036 * k - 0.10 * x, 0.0006) * smooth(0.0085, 0.0045, x) * smooth(0.0, 0.0015, x + 0.001)
    for k in range(5):  # kurze łapki
        an = -0.62 + k * 0.30
        dx, dy = x - 0.0258, y - 0.0002
        r = dx * np.cos(an) + dy * np.sin(an)
        w += 0.85 * gauss(-dx * np.sin(an) + dy * np.cos(an) - 0.0004 * np.sin(r * 500), 0.00050) * smooth(0.0003, 0.0022, r) * smooth(0.0135, 0.0055, r)
    for k in range(3):  # pod okiem
        w += 0.7 * gauss(rim - 0.0032 - 0.0019 * k - wob, 0.00050) * (1 - upl) * smooth(0.030, 0.022, x)
    nx = 0.0126 + 0.42 * np.clip(-0.0190 - y, 0, 0.03)
    w += 1.9 * gauss(x - nx, 0.0012) * smooth(-0.047, -0.039, y) * smooth(-0.0150, -0.0205, y)
    w += 1.1 * gauss(x - 0.0232 - 0.0040 * np.cos((y + 0.037) * 170), 0.0010) * smooth(-0.051, -0.046, y) * smooth(-0.0255, -0.0300, y)
    for k in range(2):  # bruzdy boczne nosa
        w += 0.6 * gauss(y + 0.0075 + 0.0034 * k + 0.55 * (x - 0.006), 0.0006) * smooth(0.0030, 0.0050, x) * smooth(0.0115, 0.0085, x)
    m = np.dstack([smooth(0.0150, 0.0185, y) * smooth(0.0, 0.8, front) * smooth(0.044, 0.036, x), smooth(0.0110, 0.0085, x) * smooth(-0.004, 0.001, y) * smooth(0.0215, 0.0175, y),
                   smooth(0.0162, 0.0120, np.abs(y + 0.0005)) * smooth(0.0100, 0.0125, x), smooth(-0.0045, -0.0085, y) * smooth(-0.058, -0.052, y)]) * front[..., None]
    m[..., 0] *= 1 - m[..., 1]; m[..., 2] *= 1 - m[..., 3]
    d = '../../assets/people/'
    n = normal_map(-gaussian_filter(w * front, 0.7) * 3.4, 0.40)
    n[..., 2] = 1 - m[..., 3]
    Image.fromarray((np.clip(m[..., :3], 0, 1) * 255 + 0.5).astype(np.uint8)).save(d + 'zmarszczki_c.jpg', quality=88, subsampling=0)
    Image.fromarray((np.clip(n, 0, 1) * 255 + 0.5).astype(np.uint8)).save(d + 'zmarszczki_n.jpg', quality=90, subsampling=0)


def body_tex():
    """skóra ciała: (barwa, wysokość porów)"""
    return tone(np.tile(BASE, (N, N, 1)), 0.13 + 0.030 * fnoise(14, 5) + 0.022 * fnoise(4, 6), 0.05 + 0.014 * fnoise(20, 7) + 0.03 * np.clip(fnoise(0.75, 8) - 0.8, 0, 1)), pores(77, 1.0)


def body_skin():
    save('skora', *body_tex(), 0.40)


def eyes():
    """cztery tęczówki (piwna, orzechowa, niebieska, szarozielona), rzut gałki od przodu"""
    H = N // 2
    g = (np.arange(H) + 0.5) / H * 2 - 1
    X, Y = np.meshgrid(g, g)
    X, Y = X * 1.064, Y * 1.064
    r, a = np.hypot(X, Y), np.arctan2(Y, X)
    out = np.zeros((N, N, 3)); hh = np.zeros((N, N))
    R = 0.50
    for k, (c0, c1, rim) in enumerate((((.150, .100, .064), (.31, .215, .135), .35), ((.195, .150, .098), (.35, .280, .180), .4), ((.170, .205, .235), (.37, .43, .48), .4), ((.16, .19, .15), (.36, .39, .30), .4))):
        rr = np.random.default_rng(10 + k)
        sc = np.tile(np.array([0.745, 0.710, 0.680]), (H, H, 1))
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
        pu = smooth(0.30, 0.36, t)[..., None]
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
    h = 0.80 * fine + 0.20 * mid + 0.03 * wide  # rzeźba i jasność z cienkich włosów: grube pasma wyglądały jak makaron
    q = np.argsort(np.argsort(h.ravel())).reshape(N, N) / (N * N - 1.0)
    v = 0.80 + 0.16 * q + 0.014 * np.clip(mid, -2, 2)
    col = np.dstack([v, v * 0.99, v * 0.975])
    save('wlosy', col, h, 0.30, 0.04 + 0.92 * r)


def share(e, u):
    global EAR, BUV
    EAR, BUV = e, u


def job(a):
    face(*a[0], **a[1])


if __name__ == '__main__':
    import os
    os.makedirs('../../assets/people', exist_ok=True)
    Q = raster()
    from concurrent.futures import ProcessPoolExecutor
    F = [(('twarz_m1', Q), dict(stubble=0.45, age=0.20, seed=1, moles=1)),
         (('twarz_m2', Q), dict(stubble=0.85, age=0.45, bushy=1.15, seed=2, tan=0.5)),
         (('twarz_m3', Q, 'old'), dict(stubble=0.45, age=0.65, bushy=1.1, seed=3, blood=0.3)),
         (('twarz_m4', Q, 'old'), dict(stubble=0.25, age=1.0, bushy=1.35, seed=4, capil=0.35)),
         (('twarz_m5', Q, 'bald'), dict(stubble=0.45, age=0.80, bushy=1.2, seed=9, blood=0.5, capil=0.3)),
         (('twarz_k1', Q, 'women'), dict(age=0.10, makeup=0.85, female=True, seed=5, pencil=True, moles=1)),
         (('twarz_k2', Q, 'women'), dict(age=0.38, makeup=0.30, female=True, seed=6, moles=2)),
         (('twarz_k3', Q, 'women'), dict(age=1.0, female=True, bushy=1.2, seed=7)),
         (('twarz_d', Q), dict(age=0.0, freckles=1.0, seed=8, moles=1, blood=0.4)),
         (('twarz_m6', Q), dict(stubble=1.0, age=0.50, bushy=1.25, seed=11, scar='policzek', capil=0.25, tan=0.2)),
         (('twarz_m7', Q), dict(stubble=0.35, age=0.28, freckles=1.1, bushy=0.95, seed=12, blood=0.9)),
         (('twarz_m8', Q), dict(stubble=0.70, age=0.72, bushy=1.1, seed=13, tan=1.1, capil=0.5, blood=0.4, scar='brew')),
         (('twarz_k4', Q, 'women'), dict(age=0.12, makeup=0.12, female=True, freckles=0.8, seed=14, bushy=1.25, blood=0.5, moles=2)),
         (('twarz_k5', Q, 'women'), dict(age=0.66, makeup=0.70, female=True, seed=15, pencil=True, moles=2)),
         (('twarz_k6', Q, 'women'), dict(age=0.0, makeup=0.55, female=True, seed=16, moles=0, soft=1.0, pencil=True))]
    with ProcessPoolExecutor(4, initializer=share, initargs=(EAR, BUV)) as ex:
        list(ex.map(job, F))
    wrinkles(Q)
    body_skin(); eyes(); hair()
    ims = [Image.open('../../assets/people/' + n) for n in ('twarz_m1_c.jpg', 'twarz_m6_c.jpg', 'twarz_m4_c.jpg', 'twarz_k1_c.jpg', 'twarz_m4_n.jpg', 'zmarszczki_c.jpg', 'zmarszczki_n.jpg', 'twarz_k4_c.jpg')]
    o = Image.new('RGB', (N * 4, N * 2))
    for i, im in enumerate(ims):
        o.paste(im, (N * (i % 4), N * (i // 4)))
    import sys
    if len(sys.argv) > 1:
        o.save(sys.argv[1], quality=85)
