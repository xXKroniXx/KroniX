# Generator dużego miasta (Chicago 1932) -> mapa „miasto”. Wywoływany z tools/maps.py.
#
# Układ (kafel = ok. 1,9 m, x na wschód, z na południe, 352 x 288):
#   zachód-północ  : wzgórza Palos z leśną drogą (mapa wysokości)
#   zachód-południe: Union Stock Yards, huta, gazownia, bocznica kolejowa
#   środek         : Polonia, Mała Italia, dzielnice mieszkaniowe, Levee
#   za rzeką       : Loop (wieżowce, pętla „L”), North Side, Chinatown, stadion
#   południe (z>224): lotnisko miejskie, tor wyścigów Hawthorne, wesołe miasteczko White City, domki za 63. ulicą
#   wschód         : Grant Park, Lincoln Park, plaże, autostrada Outer Drive, doki, jezioro
#
# Oprócz kafli zapisuje opisy, z których gra buduje geometrię i ruch uliczny:
#   street / node / edge — ulice, skrzyżowania i graf jazdy; path — drogi krzywoliniowe
#   (autostrada na wiadukcie, droga w górach); b — budynki; rail / station — kolejka „L”;
#   deco — duże obiekty; fence — ogrodzenia; hmap — wysokości terenu.
import math
import random

W, H = 352, 288
# szerokości ulic: (chodnik, jezdnia)
STREET = {'N': (1, 3), 'S': (2, 3), 'M': (2, 5), 'B': (3, 7)}
# style budynków (kolejność jak w src/town.c)
STYLES = ['tenement', 'twoflat', 'bungalow', 'commercial', 'office', 'deco', 'warehouse', 'factory', 'shed',
          'civic', 'theatre', 'church', 'gas', 'house', 'hotel', 'depot', 'showroom', 'police', 'hospital', 'garage', 'bank']
ST = {n: i for i, n in enumerate(STYLES)}
N_, S_, W_, E_ = 0, 1, 2, 3  # strona frontu
SIGNS = {'bakery': 0, 'deli': 1, 'barber': 2, 'pawn': 3, 'hardware': 4, 'laundry': 5, 'tobacco': 6, 'pharmacy': 7,
         'trattoria': 8, 'pub': 9, 'lexington': 10, 'tailor': 11, 'grocery': 12, 'chopsuey': 13, 'tea': 14, 'gino': 15,
         'bank': 16, 'theatre': 17, 'garage': 18, 'hotel': 19, 'diner': 20, 'flowers': 21, 'books': 22, 'jeweler': 23,
         'shoes': 24, 'music': 25, 'herald': 26, 'police': 27, 'hospital': 28, 'motors': 29, 'gasoline': 30, 'billiards': 31}

rnd = random.Random(1932)


class City:
    def __init__(self):
        self.g = [['#'] * W for _ in range(H)]
        self.streets, self.nodes, self.edges, self.paths = [], [], [], []
        self.blds, self.rails, self.stations, self.deco, self.fences = [], [], [], [], []
        self.parts, self.regions, self.areas = {}, [], []
        self.hm = None
        self.keep = set()  # kafle, których nie zabudowujemy (wejścia do zaułków itp.)

    # ------------------------------------------------------------ kafle
    def rect(self, x0, z0, x1, z1, ch, only=None):
        for z in range(max(0, z0), min(H - 1, z1) + 1):
            for x in range(max(0, x0), min(W - 1, x1) + 1):
                if only is None or self.g[z][x] in only:
                    self.g[z][x] = ch

    def free(self, x0, z0, x1, z1):
        if x0 < 0 or z0 < 0 or x1 >= W or z1 >= H:
            return False
        return all(self.g[z][x] == '#' for z in range(z0, z1 + 1) for x in range(x0, x1 + 1))

    # ------------------------------------------------------------ ulice
    def street(self, ax, typ, pos, a, b, name, light=True):
        """ax 'NS' (pos = lewy kafel x, a..b = z) albo 'EW' (pos = górny kafel z, a..b = x)"""
        sw, rw = STREET[typ]
        tot = 2 * sw + rw
        for t in range(a, b + 1):
            for k in range(tot):
                x, z = (pos + k, t) if ax == 'NS' else (t, pos + k)
                road = sw <= k < sw + rw
                cur = self.g[z][x]
                if cur in '~+*':  # most nad wodą
                    self.g[z][x] = '+' if road or cur == '+' else '*'
                elif road:
                    self.g[z][x] = '.'
                elif cur != '.':
                    self.g[z][x] = ','
        self.streets.append(dict(ax=ax, typ=typ, pos=pos, a=a, b=b, name=name, c=pos + tot / 2.0, hw=rw / 2.0, sw=sw, light=light))

    def build_graph(self):
        """skrzyżowania ulic prostych + końce; krawędzie między kolejnymi węzłami wzdłuż ulicy"""
        ns = [s for s in self.streets if s['ax'] == 'NS']
        ew = [s for s in self.streets if s['ax'] == 'EW']
        on = {id(s): [] for s in self.streets}
        for n in ns:
            for e in ew:
                if n['a'] - 0.5 <= e['c'] <= n['b'] + 1.5 and e['a'] - 0.5 <= n['c'] <= e['b'] + 1.5:
                    big = n['typ'] in 'MB' and e['typ'] in 'MB' or 'B' in (n['typ'], e['typ'])
                    med = big or (n['typ'] in 'SMB' and e['typ'] in 'SMB' and (n['typ'] in 'M' or e['typ'] in 'M'))
                    i = len(self.nodes)
                    self.nodes.append(dict(x=n['c'], z=e['c'], hx=n['hw'], hz=e['hw'], light=2 if big else 1 if med else 0))
                    on[id(n)].append((e['c'], i))
                    on[id(e)].append((n['c'], i))
        for s in self.streets:
            l = sorted(on[id(s)])
            for (a, i), (b, j) in zip(l, l[1:]):
                self.edges.append(dict(a=i, b=j, typ=s['typ'], pts=None))
        # sygnalizacja tylko tam, gdzie zbiegają się co najmniej 3 odcinki
        deg = [0] * len(self.nodes)
        for e in self.edges:
            deg[e['a']] += 1; deg[e['b']] += 1
        for i, n in enumerate(self.nodes):
            if deg[i] < 3: n['light'] = 0

    def node_at(self, x, z):
        best = min(range(len(self.nodes)), key=lambda i: (self.nodes[i]['x'] - x) ** 2 + (self.nodes[i]['z'] - z) ** 2)
        d = math.hypot(self.nodes[best]['x'] - x, self.nodes[best]['z'] - z)
        assert d < 6, ('brak węzła przy', x, z, d)
        return best

    def path(self, typ, pts, a=None, b=None):
        """droga krzywoliniowa (Catmull-Rom w grze): pts = [(x, z, h)]"""
        self.paths.append(dict(typ=typ, pts=pts))
        if a is not None:
            self.edges.append(dict(a=self.node_at(*a), b=self.node_at(*b), typ=typ, pts=len(self.paths) - 1))

    # ------------------------------------------------------------ zabudowa
    def bld(self, x, z, w, d, floors, style, front, sign=-1, ch='U', force=False):
        if not force and not self.free(x, z, x + w - 1, z + d - 1):
            return False
        for zz in range(z, z + d):
            for xx in range(x, x + w):
                if self.g[zz][xx] in '#' or force and self.g[zz][xx] not in 'DGan':
                    self.g[zz][xx] = ch
        self.blds.append((x, z, w, d, floors, ST[style], front, sign, rnd.randrange(1000)))
        return True

    def pick(self, kind):
        """szerokość, piętra, styl, szyld dla działki w dzielnicy danego typu"""
        r = rnd.random()
        shops = ['bakery', 'deli', 'barber', 'pawn', 'hardware', 'laundry', 'tobacco', 'pharmacy', 'tailor', 'grocery',
                 'diner', 'flowers', 'books', 'jeweler', 'shoes', 'music', 'billiards']
        s = SIGNS[rnd.choice(shops)]
        if kind == 'poor':
            if r < 0.34: return rnd.randint(4, 7), rnd.choice([2, 3, 3]), 'commercial', s
            return rnd.randint(4, 6), rnd.choice([2, 3, 3, 4]), 'tenement', -1
        if kind == 'res':
            if r < 0.45: return rnd.randint(4, 5), 2, 'twoflat', -1
            if r < 0.80: return rnd.randint(4, 5), 1, 'bungalow', -1
            return rnd.randint(4, 6), 3, 'tenement', -1
        if kind == 'shops':
            if r < 0.80: return rnd.randint(4, 8), rnd.choice([2, 3, 3, 4]), 'commercial', s
            return rnd.randint(5, 7), rnd.choice([3, 4]), 'tenement', -1
        if kind == 'vice':
            if r < 0.6: return rnd.randint(4, 7), rnd.choice([2, 3]), 'commercial', rnd.choice([SIGNS['pub'], SIGNS['billiards'], SIGNS['pawn'], SIGNS['tobacco'], SIGNS['diner'], SIGNS['barber'], SIGNS['lexington']])
            return rnd.randint(4, 6), rnd.choice([3, 4]), 'tenement', -1
        if kind == 'china':
            if r < 0.75: return rnd.randint(4, 7), rnd.choice([2, 3]), 'commercial', rnd.choice([SIGNS['chopsuey'], SIGNS['tea'], SIGNS['grocery'], SIGNS['laundry']])
            return rnd.randint(4, 6), 3, 'tenement', -1
        if kind == 'north':
            if r < 0.4: return rnd.randint(5, 8), rnd.choice([3, 4, 5]), 'commercial', s
            if r < 0.6: return rnd.randint(8, 12), rnd.randint(6, 9), 'office', -1
            return rnd.randint(5, 7), rnd.choice([3, 4]), 'twoflat' if r > 0.85 else 'tenement', -1
        if kind == 'down':
            if r < 0.30: return rnd.randint(8, 13), rnd.randint(12, 22), 'deco', -1
            if r < 0.80: return rnd.randint(7, 12), rnd.randint(7, 14), 'office', s if r < 0.7 else -1
            return rnd.randint(5, 8), rnd.randint(4, 6), 'commercial', s
        if kind == 'ware':
            return rnd.randint(8, 14), rnd.choice([2, 3, 4, 5]), 'warehouse', -1
        if kind == 'ind':
            if r < 0.4: return rnd.randint(12, 20), 1, 'factory', -1
            if r < 0.7: return rnd.randint(9, 15), rnd.choice([2, 3]), 'warehouse', -1
            return rnd.randint(7, 12), 1, 'shed', -1
        raise KeyError(kind)

    def row(self, x0, x1, z0, z1, front, kind):
        """pierzeja: działki obok siebie wzdłuż ulicy (front N/S wzdłuż x, W/E wzdłuż z)"""
        ns = front in (N_, S_)
        t, end = (x0, x1) if ns else (z0, z1)
        while t <= end:
            w, fl, st, sg = self.pick(kind)
            rest = end - t + 1
            if rest - w < 4: w = rest if rest <= 14 else w
            if w < 3: break
            gap = 1 if st in ('bungalow', 'twoflat') and rest - w >= 5 else 0
            dep = (z1 - z0 + 1) if ns else (x1 - x0 + 1)
            yard = 0
            if st == 'bungalow': yard = 2
            elif st == 'twoflat' and dep >= 7: yard = 1
            d = dep - yard
            if st in ('bungalow', 'twoflat'): d = min(d, 7)
            if ns:
                zb = z0 + yard if front == N_ else z1 - yard - d + 1
                ok = self.free(t, z0, t + w - 1, z1) and self.bld(t, zb, w, d, fl, st, front, sg)
                if ok and yard: self.rect(t, z0 if front == N_ else z1 - yard + 1, t + w - 1, z0 + yard - 1 if front == N_ else z1, '"', '#')
            else:
                xb = x0 + yard if front == W_ else x1 - yard - d + 1
                ok = self.free(x0, t, x1, t + w - 1) and self.bld(xb, t, d, w, fl, st, front, sg)
                if ok and yard: self.rect(x0 if front == W_ else x1 - yard + 1, t, x0 + yard - 1 if front == W_ else x1, t + w - 1, '"', '#')
            if not ok:
                t += 1
                continue
            t += w + gap

    def block(self, x0, z0, x1, z1, kind, kind2=None, sides='NSWE'):
        """kwartał: pierzeje od ulic, w środku zaułek i podwórza"""
        kind2 = kind2 or kind
        bw, bd = x1 - x0 + 1, z1 - z0 + 1
        maxd = {'down': 10, 'ware': 9, 'ind': 10, 'north': 8}.get(kind, 7)
        if 'N' in sides and 'S' in sides:
            if bd >= 13:
                dn = min(maxd, (bd - 2) // 2); ds = min(maxd, (bd - 2) // 2)
            elif bd >= 8:
                dn = bd // 2; ds = bd - dn
            else:
                dn, ds = bd, 0
        elif 'N' in sides: dn, ds = min(maxd, bd), 0
        elif 'S' in sides: dn, ds = 0, min(maxd, bd)
        else: dn = ds = 0
        if dn: self.row(x0, x1, z0, z0 + dn - 1, N_, kind)
        if ds: self.row(x0, x1, z1 - ds + 1, z1, S_, kind2)
        mz0, mz1 = z0 + dn, z1 - ds
        gap = mz1 - mz0 + 1
        if gap >= 9:  # głęboki kwartał: pierzeje boczne, zaułki po obu stronach
            dw = min(maxd, (bw - 2) // 2 if 'W' in sides and 'E' in sides else bw)
            a = mz0 + (2 if dn else 0); b = mz1 - (2 if ds else 0)
            if 'W' in sides: self.row(x0, x0 + dw - 1, a, b, W_, kind2)
            if 'E' in sides: self.row(x1 - dw + 1, x1, a, b, E_, kind2)
        # reszta: zaułki (bruk) i podwórza
        yard = '"' if kind in ('res',) else ':'
        self.rect(x0, z0, x1, z1, yard, '#')
        if gap >= 2:
            for z in range(mz0, mz1 + 1):
                for x in range(x0, x1 + 1):
                    if self.g[z][x] == '"': self.g[z][x] = '"' if z not in (mz0 + gap // 2, mz0 + gap // 2 - 1) else ':'
        # rekwizyty podwórzowe
        for _ in range(int(bw * max(1, gap) / 26)):
            x, z = rnd.randint(x0, x1), rnd.randint(mz0, max(mz0, mz1))
            if self.g[z][x] == ':' and any(self.g[z + dz][x + dx] == 'U' for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= z + dz < H and 0 <= x + dx < W):
                self.g[z][x] = rnd.choice('XkkX') if kind != 'res' else 'k'
            elif self.g[z][x] == '"' and gap >= 4:
                self.g[z][x] = 'T'

    # ------------------------------------------------------------ dawne dzielnice (z fabułą)
    def paste(self, name, rows, ox, oz):
        for z, r in enumerate(rows):
            for x, ch in enumerate(r):
                self.g[oz + z][ox + x] = ch
        self.parts[name] = (ox, oz, len(rows[0]), len(rows))

    def lots_from_tiles(self, ox, w, zrow, front, z0, z1, kinds):
        """działki dla wklejonych pierzei: grupy liter w rzędzie parteru zrow; z0..z1 = głębokość"""
        r = self.g[zrow]
        x = ox
        n = 0
        while x < ox + w:
            c = r[x]
            if c not in 'RWwGaDgHU#n':
                x += 1
                continue
            e = x
            fancy = c in 'GaDwg'
            while e + 1 < ox + w and r[e + 1] in 'RWwGaDgHU#n' and (r[e + 1] in 'GaDwg') == fancy: e += 1
            while x <= e:
                ln = e - x + 1
                seg = ln if fancy or ln <= 7 else (ln // 2 if ln <= 12 else 5)
                txt = ''.join(r[x:x + seg])
                st, fl, sg = kinds(txt, n)
                za, zb = z0, z1
                # głębokość tylko tam, gdzie wolno
                while za < zrow - 1 and front == S_ and not all(self.g[za][q] in '#RWwg' for q in range(x, x + seg)): za += 1
                while zb > zrow + 1 and front == N_ and not all(self.g[zb][q] in '#RWwg' for q in range(x, x + seg)): zb -= 1
                self.bld(x, za, seg, zb - za + 1, fl, st, front, sg, force=True)
                x += seg
                n += 1


def fmt(v):
    s = '%.2f' % v
    return s.rstrip('0').rstrip('.')


def build(parts_rows):
    """parts_rows: nazwa -> wiersze kafli wklejanych dzielnic; zwraca City"""
    c = City()
    # ================================================================ woda
    RZ0, RZ1 = 68, 78         # główny nurt rzeki
    c.rect(180, RZ0, W - 1, RZ1, '~')
    c.rect(180, RZ0, 189, H - 1, '~')      # South Branch
    shore = [0] * H
    for z in range(H):
        s = 316 + 3.0 * math.sin(z * 0.045 + 0.6) + 1.6 * math.sin(z * 0.13)
        if 52 <= z <= 82: s = 318
        if z > 150: s -= (z - 150) * 0.05
        shore[z] = int(round(s))
        c.rect(shore[z], z, W - 1, z, '~')
    # ================================================================ ulice
    st = c.street
    st('EW', 'M', 20, 86, 300, 'Grand Avenue')
    st('EW', 'S', 46, 95, 276, 'Chicago Avenue')
    st('EW', 'S', 58, 95, 317, 'Kinzie Street')
    st('EW', 'M', 80, 190, 276, 'Wacker Drive')
    st('EW', 'S', 76, 95, 168, 'Fulton Street')
    st('EW', 'S', 95, 95, 276, 'Lake Street')
    st('EW', 'S', 112, 95, 300, 'Taylor Street')
    st('EW', 'M', 130, 190, 276, 'Jackson Boulevard')
    st('EW', 'S', 143, 86, 276, 'Roosevelt Road')
    st('EW', 'M', 172, 12, 300, 'Cermak Road')
    st('EW', 'S', 192, 12, 276, '35th Street')
    st('EW', 'M', 226, 46, 276, 'Garfield Boulevard')
    st('EW', 'M', 266, 86, 276, '63rd Street')
    st('NS', 'M', 86, 20, 274, 'Ashland Avenue')
    st('NS', 'M', 165, 20, 274, 'Halsted Street')
    st('NS', 'M', 226, 226, 274, 'South State Street')
    st('NS', 'S', 198, 20, 198, 'Wells Street')
    st('NS', 'M', 226, 20, 180, 'State Street')
    st('NS', 'S', 248, 80, 180, 'Wabash Avenue')
    st('NS', 'B', 264, 20, 274, 'Michigan Avenue')
    st('NS', 'S', 12, 172, 216, 'Packers Avenue')
    st('NS', 'M', 46, 146, 234, 'Western Avenue')
    # ================================================================ wklejone dzielnice
    PX, IX, MZ = 95, 129, 110
    c.paste('polonia', parts_rows['polonia'], PX, MZ)
    c.paste('italia', parts_rows['italia'], IX, MZ)
    c.paste('chinatown', parts_rows['chinatown'], 206, 190)
    c.paste('doki', parts_rows['doki'], 318, 54)
    # auta i ciężarówki z dawnych dzielnic: tylko przy krawężniku; pas ruchu wolny
    for nm in ('polonia', 'italia', 'chinatown'):
        ox, oz, w, h = c.parts[nm]
        for z in range(oz, oz + h):
            for x in range(ox, ox + w):
                if c.g[z][x] in 'cC-|': c.g[z][x] = '.'
        for z in range(oz + 2, oz + 9):     # otwarte końce ulicy
            ch = '.' if oz + 4 <= z <= oz + 6 else ','
            for x in (ox, ox + w - 1): c.g[z][x] = ch
    # przecznice przez Polonię i Małą Italię (wąskie)
    for (x0, nm) in ((102, 'Paulina Street'), (143, 'Racine Avenue')):
        st('NS', 'N', x0, 24, 195, nm)
    # ================================================================ stacje benzynowe i parkingi (place zarezerwowane przed zabudową)
    YAW = {S_: 0.0, N_: math.pi, E_: math.pi / 2, W_: -math.pi / 2}
    def lot(x0, z0, x1, z1): c.rect(x0, z0, x1, z1, 'o')
    def gas(x0, z0, front):
        """działka 12 x 7 kafli (front N/S) albo 7 x 12 (front W/E)"""
        w, d = (12, 7) if front in (N_, S_) else (7, 12)
        lot(x0, z0, x0 + w - 1, z0 + d - 1)
        c.deco.append(('gasstation', x0 + w / 2.0, z0 + d / 2.0, YAW[front], 1.0))
    def parkrow(x0, z0, x1, z1, front, booth=True):
        """plac z jednym rzędem stanowisk przy tylnej krawędzi; front = strona wjazdu"""
        lot(x0, z0, x1, z1)
        w, d = x1 - x0 + 1, z1 - z0 + 1
        ln, dep = (w, d) if front in (N_, S_) else (d, w)
        n = int((ln - (1.2 if booth else 0.2)) / 1.5)
        k = dep / 2.0 - 1.5      # środek rzędu od środka placu, w stronę tyłu
        cx, cz = x0 + w / 2.0, z0 + d / 2.0
        a = YAW[front]; bx, bz = -math.sin(a) * k, -math.cos(a) * k
        c.deco.append(('parkrow', cx + bx, cz + bz, a, float(n)))
        if booth:
            e = ln / 2.0 - 0.55
            c.deco.append(('parkbooth', cx + bx + math.cos(a) * e, cz + bz - math.sin(a) * e, a, 1.0))
    gas(95, 29, W_); gas(107, 150, N_); gas(153, 181, N_); gas(252, 29, N_); gas(252, 181, N_); gas(55, 181, N_); gas(252, 259, S_); gas(95, 235, N_)
    parkrow(235, 89, 247, 94, S_); parkrow(198, 199, 205, 216, E_); parkrow(148, 102, 164, 106, N_); parkrow(148, 188, 164, 191, S_)
    parkrow(213, 53, 225, 57, S_); parkrow(205, 163, 214, 171, S_); parkrow(213, 259, 225, 265, S_); parkrow(72, 236, 85, 243, N_); parkrow(148, 235, 164, 240, N_)
    # ================================================================ duże punkty miasta (najpierw)
    B = c.bld
    # Loop
    B(206, 119, 13, 11, 5, 'civic', S_)                    # ratusz (City Hall)
    B(205, 150, 20, 12, 3, 'depot', N_)                    # dworzec
    B(236, 102, 11, 10, 6, 'theatre', S_, SIGNS['theatre']) # teatr
    B(255, 119, 9, 11, 14, 'hotel', E_, SIGNS['lexington']) # hotel Lexington
    B(255, 89, 9, 6, 20, 'deco', E_)
    B(235, 119, 13, 11, 24, 'deco', W_)
    B(206, 102, 20, 10, 6, 'bank', S_, SIGNS['bank'])
    B(190, 119, 8, 11, 8, 'warehouse', E_)
    # policja, szpital, salon samochodowy, stacje benzynowe
    B(174, 102, 6, 10, 3, 'police', S_, SIGNS['police'])
    B(152, 150, 13, 10, 5, 'hospital', N_, SIGNS['hospital'])
    B(255, 153, 9, 12, 2, 'showroom', E_, SIGNS['motors'])
    B(235, 181, 14, 9, 2, 'garage', N_, SIGNS['garage'])
    # kościół św. Stanisława (Polonia) i drewniane domki
    B(110, 130, 9, 13, 3, 'church', S_)
    # posiadłość nad jeziorem („willa”)
    B(284, 185, 10, 7, 2, 'house', W_)
    B(284, 200, 9, 8, 2, 'house', W_); B(284, 212, 10, 7, 2, 'house', W_)
    # stadion
    c.areas.append(('stadium', 206, 202, 40, 20))
    c.rect(206, 202, 245, 221, 'O', '#'); c.rect(212, 207, 239, 216, '"', 'O'); c.rect(224, 202, 227, 206, 'o', 'O')
    # ================================================================ kwartały
    bl = c.block
    # pierzeje wklejonych dzielnic
    def pol(txt, n):
        if 'G' in txt: return 'commercial', 3, SIGNS['bakery']
        if 'D' in txt: return 'tenement', 3, -1
        return ('tenement', [3, 4, 2, 3][n % 4], -1) if n % 3 else ('commercial', 3, [SIGNS['deli'], SIGNS['barber'], SIGNS['grocery'], SIGNS['laundry']][n % 4])
    def ita(txt, n):
        if 'gggDggg' in txt: return 'church', 3, -1
        if 'GDG' in txt and 'w' in txt and n > 5: return 'commercial', 3, SIGNS['gino']
        if 'GaDaG' in txt: return 'commercial', 3, SIGNS['trattoria']
        if 'aDa' in txt: return 'commercial', 3, SIGNS['pub']
        if 'GDG' in txt: return 'commercial', 3, SIGNS['tailor']
        return ('tenement', [3, 4, 3][n % 3], -1) if n % 2 else ('commercial', 3, [SIGNS['flowers'], SIGNS['tobacco'], SIGNS['barber']][n % 3])
    def chi(txt, n):
        if 'aaDaa' in txt or 'Daa' in txt: return 'commercial', 3, SIGNS['tea']
        if 'G' in txt or 'a' in txt: return 'commercial', 3, SIGNS['chopsuey']
        return 'commercial' if n % 2 else 'tenement', 3, [SIGNS['laundry'], SIGNS['grocery']][n % 2]
    for (nm, f, dn, ds) in (('polonia', pol, 4, 5), ('italia', ita, 4, 5), ('chinatown', chi, 4, 1)):
        ox, oz, w, h = c.parts[nm]
        c.lots_from_tiles(ox, w, oz + 1, S_, oz + 1 - dn, oz + 1, f)
        c.lots_from_tiles(ox, w, oz + 9, N_, oz + 9, oz + 9 + ds, f)
    # Polonia: podwórza za kamienicami, dzielnice mieszkaniowe na północ i południe
    for (x0, x1) in ((95, 101), (107, 142), (148, 164)):
        bl(x0, 29, x1, 45, 'res')
        bl(x0, 53, x1, 57, 'poor')
        bl(x0, 65, x1, 75, 'poor')
        bl(x0, 83, x1, 94, 'ware' if x0 == 148 else 'poor', 'poor')
        bl(x0, 102, x1, 106, 'poor', sides='N')
        bl(x0, 125, x1, 142, 'poor', sides='SWE')
        bl(x0, 150, x1, 171, 'res', 'vice')
        bl(x0, 181, x1, 191, 'vice', 'poor')
        bl(x0, 199, x1, 204, 'poor', sides='N')
    # zachodni brzeg South Branch: magazyny
    for (z0, z1) in ((29, 45), (53, 57), (65, 94), (102, 111), (119, 142), (150, 171), (181, 191), (199, 216)):
        bl(174, z0, 179, z1, 'ware', sides='W' if z1 - z0 > 8 else 'N')
        if z0 >= 80: bl(190, z0 if z0 != 65 else 89, 197, z1, 'ware', sides='E' if z1 - z0 > 8 else 'N')
    bl(190, 89, 197, 94, 'ware', sides='S')
    # North Side
    for (x0, x1) in ((205, 225), (235, 263)):
        bl(x0, 29, x1, 45, 'north')
        bl(x0, 53, x1, 57, 'shops')
    bl(180, 29, 197, 45, 'north'); bl(180, 53, 197, 57, 'shops')
    for (x0, x1) in ((174, 197), (205, 225), (235, 263)):
        bl(x0, 8, x1, 19, 'north', sides='S')
    for (x0, x1) in ((95, 142), (143, 164)):
        bl(x0, 8, x1, 19, 'res', sides='S')
    bl(190, 65, 263, 67, 'ware', sides='N')
    # Loop
    for (x0, x1) in ((205, 225), (235, 247), (255, 263)):
        bl(x0, 89, x1, 94, 'down', sides='S')
        bl(x0, 102, x1, 111, 'down')
        bl(x0, 119, x1, 129, 'down')
        bl(x0, 139, x1, 142, 'shops', sides='N')
        bl(x0, 150, x1, 171, 'north', 'shops')
    # południe
    for (x0, x1) in ((235, 247), (248, 263)):
        bl(x0, 181, x1, 191, 'shops', 'res')
    bl(205, 181, 234, 186, 'vice', sides='N')
    bl(190, 181, 197, 191, 'poor', sides='N')
    bl(248, 199, 263, 216, 'res'); bl(190, 199, 205, 216, 'ware', sides='N')
    # ================================================================ nowe południe (z > 224)
    for (z0, z1) in ((235, 265),):
        bl(174, z0, 179, z1, 'ware', sides='W'); bl(190, z0, 192, z1, 'ware', sides='S')
        bl(235, z0, 263, z0 + 13, 'res'); bl(235, z1 - 12, 263, z1, 'res', sides='WS')
    for (x0, x1) in ((95, 142), (143, 164), (190, 225), (235, 263)):
        bl(x0, 275, x1, 286, 'res' if x0 != 143 else 'poor', sides='N')
    bl(174, 275, 179, 286, 'ware', sides='N')
    # lotnisko miejskie: dworzec z wieżą, hangary, płyta, pas żużlowy, trawa
    c.rect(0, 235, 85, 287, '"', '#')
    c.rect(6, 244, 84, 251, 'o'); c.rect(72, 235, 75, 243, 'o')
    c.rect(3, 262, 84, 268, '/'); c.rect(40, 252, 43, 261, '/')
    c.rect(78, 252, 85, 254, 'o')
    c.deco.append(('terminal', 59, 239.5, 0, 1.0)); c.deco.append(('hangar', 15, 239.5, 0, 1.0)); c.deco.append(('hangar', 33, 239.5, 0, 1.0))
    c.deco.append(('trimotor', 58, 247.6, 1.75, 1.0)); c.deco.append(('biplane', 24, 247.5, 0.3, 1.0)); c.deco.append(('biplane', 41, 247.8, -0.5, 1.0)); c.deco.append(('biplane', 10, 256, 2.2, 1.0))
    c.deco.append(('windsock', 72, 257, 0, 1.0))
    c.fences.append((46, 235, 53, 235, 1)); c.fences.append((66, 235, 71, 235, 1)); c.fences.append((2, 235, 45, 235, 1))
    # tor wyścigów konnych Hawthorne
    c.rect(107, 235, 164, 265, '"', '#')
    HCX, HCZ, HLX, HR = 136.0, 253.5, 15.0, 10.2      # środek, półdługość prostej, promień łuku
    for z in range(240, 266):
        for x in range(107, 165):
            ex = max(0.0, abs(x + 0.5 - HCX) - HLX); r = math.hypot(ex, z + 0.5 - HCZ)
            if 6.6 <= r <= HR + 0.6: c.g[z][x] = 'v'
    c.rect(118, 235, 146, 241, 'o')
    c.deco.append(('racetrack', HCX, HCZ, 0, 1.0)); c.deco.append(('grandstand', 132, 238.4, 0, 1.0))
    # wesołe miasteczko White City
    c.rect(193, 235, 225, 265, '/', '#')
    for (x0, z0, x1, z1) in ((194, 236, 199, 239), (221, 241, 225, 247), (194, 260, 211, 264)): c.rect(x0, z0, x1, z1, '"', '/')
    c.deco.append(('whitecity', 211, 235.8, math.pi, 1.0)); c.deco.append(('ferriswheel', 202, 254, 0.35, 1.0)); c.deco.append(('carousel', 216, 249, 0, 1.0))
    c.deco.append(('tent', 200, 243.5, 0, 1.0)); c.deco.append(('tent', 208, 243, 1, 0.8)); c.deco.append(('bandstand', 209, 256, 0, 0.9))
    for k, (x, z) in enumerate(((205.5, 239.8), (209, 239.8), (218, 240), (222, 254.5))): c.deco.append(('stall', x, z, 0 if k < 3 else 1.5708, 1.0))
    # ciąg dalszy bocznicy i pas między 35. ulicą a Garfield
    c.rect(2, 223, 85, 225, 'l', '#'); c.rect(95, 217, 263, 225, '"', '#')
    # ================================================================ przemysł (zachód-południe)
    bl(55, 181, 85, 191, 'ind')
    bl(19, 181, 45, 191, 'ind')
    c.rect(2, 112, 85, 171, 'l', '#')
    c.rect(2, 181, 85, 222, 'l', '#')
    def yardb(x, z, w, d, fl, style, front, sign=-1):
        c.rect(x, z, x + w - 1, z + d - 1, '#', 'l:'); B(x, z, w, d, fl, style, front, sign)
    # huta: hala, piec, kominy
    yardb(56, 150, 24, 12, 2, 'factory', S_)
    yardb(56, 163, 14, 7, 3, 'warehouse', S_)
    for (x, z, s) in ((53, 152, 1.3), (53, 157, 1.15), (82, 153, 1.4), (82, 160, 1.0), (72, 166, 0.9)):
        c.deco.append(('chimney', x + 0.5, z + 0.5, 0, s))
    c.deco.append(('gasholder', 34.5, 162.5, 0, 1.0)); c.deco.append(('gasholder', 21.5, 163.5, 0, 0.85))
    # tartak i skład drewna, hałdy węgla, magazyny przy drodze zakładowej
    for z in range(150, 170): c.rect(38, z, 39, z, ':', 'l')
    yardb(5, 148, 13, 8, 1, 'shed', S_); yardb(22, 146, 15, 9, 1, 'factory', S_); yardb(62, 122, 18, 9, 1, 'shed', S_)
    yardb(30, 114, 16, 9, 2, 'warehouse', S_); yardb(50, 113, 10, 7, 1, 'shed', S_)
    for (x, z) in ((24, 158), (28, 158), (26, 160), (6, 160), (6, 163), (9, 161), (64, 134), (68, 134), (72, 134), (64, 137), (68, 137)):
        c.deco.append(('lumber', x + 0.5, z + 0.5, (x + z) % 2 * 1.5708, 1.0))
    for (x, z, s) in ((44, 124, 1.2), (49, 126, 0.9), (80, 114, 1.0), (3, 168, 0.8)): c.deco.append(('coal', x + 0.5, z + 0.5, 0, s))
    c.deco.append(('watertower', 75.5, 166.5, 0, 1.0))
    # praca przy ciężarówkach (src/praca.c): stos skrzyń, auto 3,4 kafla dalej w stronę yaw; niżej ciężarówki na postoju
    for k, (x, z, a) in enumerate(((36.0, 211.6, 1.5708), (36.0, 217.4, 1.5708), (75.2, 141.0, 1.5708), (41.0, 150.4, 0.0), (335.2, 60.7, -1.5708), (66.0, 249.6, 1.5708))): c.deco.append(('loadbay', x, z, a, 1.0 + k * 0.01))
    for (x, z, a, t) in ((52.6, 123.6, 0.4, 1), (77.0, 118.0, 1.7, 1), (59.0, 211.6, 0.0, 2), (80.6, 146.9, 0.0, 3), (29.0, 220.3, 0.1, 3), (40.4, 131.0, -1.4, 0)): c.deco.append(('truckspot', x, z, a, float(t)))
    # Union Stock Yards: brama, zagrody, rzeźnia
    c.deco.append(('stockgate', 8.5, 199.5, 0, 1.0))
    yardb(20, 200, 24, 10, 4, 'warehouse', N_)
    for px in (2, 6):
        for pz in range(182, 212, 5):
            if pz in (197, ): continue
            c.fences.append((px, pz, px + 4, pz + 5, 0))
            if (px + pz) % 3: c.deco.append(('cattle', px + 2, pz + 2.5, (px * pz) % 6, 1))
    # bocznica kolejowa z wagonami (południe) i silosy
    for z in range(206, 220):
        for x in range(56, 164):
            if c.g[z][x] in '#l:': c.g[z][x] = 'E' if (z - 206) % 4 in (1, 2) else 'l'
    c.rect(95, 205, 164, 222, 'l', '#')
    for i, (x, z) in enumerate([(62, 208), (69, 208), (76, 208), (98, 208), (105, 208), (125, 212), (132, 212), (139, 212), (66, 216), (73, 216), (110, 216), (117, 216)]):
        c.deco.append(('boxcar' if i % 4 else 'tankcar', x + 0.5, z, 0, 1.0))
    c.deco.append(('locomotive', 146, 208, 0, 1.0))
    c.deco.append(('silo', 154.5, 215.5, 0, 1.0)); c.deco.append(('silo', 159.5, 215.5, 0, 1.0))
    c.deco.append(('crane', 176.5, 206.5, 0, 1.0))
    # ================================================================ parki i jezioro
    # Grant Park z fontanną
    c.rect(277, 84, 317, 171, '"', '#')
    c.rect(277, 65, 317, 67, '"', '#'); c.rect(277, 79, 317, 83, '"', '#')
    for z in (100, 122, 140, 156):
        c.rect(277, z, 300, z + 1, '/', '"')
    for x in (283, 294):
        c.rect(x, 86, x + 1, 170, '/', '"')
    for z in range(122, 142):
        for x in range(278, 300):
            r = math.hypot(x + 0.5 - 289, z + 0.5 - 131.5)
            if r < 8.2: c.g[z][x] = '/'
    c.deco.append(('fountain', 289, 131.5, 0, 1.0))
    # targ przy Maxwell Street (podwórze między kościołem a Racine)
    for z in (127, 130, 133):
        for x in range(121, 135, 4):
            if all(c.g[zz][xx] in ':Xk' for zz in range(z, z + 2) for xx in range(x, x + 3)):
                c.rect(x, z, x + 2, z + 1, ':'); c.deco.append(('stall', x + 1.5, z + 1, 0, 1.0))
    c.deco.append(('statue', 284, 101, 0, 1.0)); c.deco.append(('bandstand', 288, 151, 0, 1.0))
    # Lincoln Park z laguną
    c.rect(277, 8, 317, 57, '"', '#')
    for z in range(30, 56):
        for x in range(278, 303):
            a = ((x - 290) / 7.0) ** 2 + ((z - 42 - 2 * math.sin(x * 0.5)) / 6.0) ** 2
            if a < 1: c.g[z][x] = '~'
            elif a < 1.9: c.g[z][x] = '/'
    c.deco.append(('statue', 280, 32, 1.57, 1.0)); c.deco.append(('gazebo', 299, 32, 0, 1.0))
    # plaża
    for z in range(2, 52):
        for x in range(306, shore[z]):
            if c.g[z][x] == '"' and x >= shore[z] - 7: c.g[z][x] = 'v'
    for z in range(150, 286):
        for x in range(300, shore[z]):
            if c.g[z][x] in '"#' and x >= shore[z] - 5: c.g[z][x] = 'v'
    c.rect(277, 172, 317, 286, '"', '#')      # Kenwood i Jackson Park
    for z in range(238, 262):
        for x in range(281, 303):
            a = ((x - 292) / 8.0) ** 2 + ((z - 250 - 1.6 * math.sin(x * 0.45)) / 7.0) ** 2
            if a < 1: c.g[z][x] = '~'
            elif a < 1.7: c.g[z][x] = '/'
    c.deco.append(('gazebo', 283, 241, 0, 1.0)); c.deco.append(('statue', 280, 264, 1.57, 1.0))
    # molo i latarnia morska
    c.rect(shore[92], 91, 340, 93, '=', '~')
    c.deco.append(('lighthouse', 341.5, 92.5, 0, 1.0)); c.rect(340, 90, 343, 94, 'o', '~')
    c.rect(shore[30], 29, 336, 31, '=', '~')
    c.deco.append(('boat', 325, 35, 0.4, 1.0)); c.deco.append(('boat', 330, 98, 1.9, 1.2)); c.deco.append(('freighter', 334, 73.5, 0, 1.0))
    c.deco.append(('boat', 230, 74, 0.05, 1.0)); c.deco.append(('boat', 185, 160, 1.6, 1.0))
    # drzewa w parkach
    for z in range(8, 286):
        for x in range(277, 318):
            if c.g[z][x] != '"': continue
            if (x * 73 + z * 151 + x * z * 7) % 100 < 7 and all(c.g[z + dz][x + dx] in '"T' for dx in (-1, 0, 1) for dz in (-1, 0, 1)):
                if not (302 <= x <= 313): c.g[z][x] = 'T' if (x + z) % 3 else 'N'
    # ================================================================ wzgórza (mapa wysokości)
    HX0, HZ0, HX1, HZ1 = 0, 0, 84, 110
    bumps = [(18, 30, 15, 9.5), (44, 22, 12, 6.0), (30, 58, 17, 8.0), (62, 48, 11, 4.2), (8, 80, 14, 9.0), (48, 86, 13, 5.0), (4, 8, 16, 11.0), (68, 78, 9, 2.6)]
    def raw(x, z):
        h = sum(a * math.exp(-((x - bx) ** 2 + (z - bz) ** 2) / (2.0 * (r * 0.62) ** 2)) for bx, bz, r, a in bumps)
        h += 0.35 * math.sin(x * 0.21 + 1) * math.sin(z * 0.17) + 0.12 * math.sin(x * 0.6) * math.cos(z * 0.5)
        h += max(0, 10 - x) * 0.35 + max(0, 8 - z) * 0.3
        k = min(1, max(0, (80 - x) / 14.0)) * min(1, max(0, (106 - z) / 14.0))
        return max(0.0, h) * (k * k * (3 - 2 * k))
    hm = [[raw(x, z) for x in range(HX1 + 1)] for z in range(HZ1 + 1)]
    c.rect(0, 0, 85, 111, ';', '#')
    # droga w górach (serpentyny): z Grand/Ashland na zachód, przełęcz, zjazd do autostrady
    mtn = [(90.5, 24.5), (78, 24.8), (68, 27), (60, 34), (52, 38), (43, 35), (35, 40), (29, 47), (22, 45), (14, 50),
           (13, 61), (22, 67), (33, 70), (40, 76), (36, 86), (26, 90), (18, 97), (14, 108), (13, 120)]
    c.build_graph()
    # ================================================================ drogi krzywoliniowe
    def catmull(pts, step=1.0):
        out = []
        P = [pts[0]] + pts + [pts[-1]]
        for i in range(1, len(P) - 2):
            p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]
            n = max(2, int(math.dist(p1[:2], p2[:2]) / step))
            for k in range(n):
                t = k / n
                out.append(tuple(0.5 * ((2 * p1[j]) + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t * t + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t ** 3) for j in range(len(p1))))
        out.append(pts[-1])
        return out
    # wygładzony profil drogi i wcięcie terenu wokół niej
    fine = catmull([(x, z) for x, z in mtn], 0.7)
    prof = [raw(min(HX1, x), min(HZ1, z)) if x <= HX1 and z <= HZ1 else 0.0 for x, z in fine]
    for _ in range(90):
        prof = [prof[0]] + [(prof[i - 1] + prof[i] * 2 + prof[i + 1]) / 4 for i in range(1, len(prof) - 1)] + [prof[-1]]
    best = [[(1e9, 0.0)] * (HX1 + 1) for _ in range(HZ1 + 1)]
    for (x, z), h in zip(fine, prof):
        for zz in range(max(0, int(z) - 8), min(HZ1, int(z) + 9) + 1):
            for xx in range(max(0, int(x) - 8), min(HX1, int(x) + 9) + 1):
                d = math.hypot(xx - x, zz - z)
                if d < best[zz][xx][0]: best[zz][xx] = (d, h)
    for zz in range(HZ1 + 1):
        for xx in range(HX1 + 1):
            d, h = best[zz][xx]
            if d < 8:
                k = 1 if d < 2.6 else 1 - (d - 2.6) / 5.4
                k = max(0.0, min(1.0, k)); k = k * k * (3 - 2 * k)
                hm[zz][xx] = hm[zz][xx] * (1 - k) + (h - (0.03 if d < 2.4 else 0)) * k
    # drzewa, głazy, chata i punkt widokowy (z dala od drogi)
    for z in range(1, 111):
        for x in range(1, 86):
            if c.g[z][x] != ';': continue
            d = best[min(z, HZ1)][min(x, HX1)][0] if x <= HX1 else abs(z - 24.5)
            if d < 3.0:
                c.g[z][x] = 'l' if d < 2.0 else ';'
                continue
            q = rnd.random()
            dens = 0.10 if hm[min(z, HZ1)][min(x, HX1)] > 0.6 else 0.035
            if q < dens and all(c.g[z + dz][x + dx] not in 'NTZ' for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1))): c.g[z][x] = 'N' if q < dens * 0.72 else 'T'
            elif q > 0.994: c.g[z][x] = '^'
    def flat(x0, z0, x1, z1):
        hh = sum(hm[z][x] for z in range(z0, z1 + 2) for x in range(x0, x1 + 2)) / ((z1 - z0 + 2) * (x1 - x0 + 2))
        for z in range(z0 - 3, z1 + 5):
            for x in range(x0 - 3, x1 + 5):
                if not (0 <= z <= HZ1 and 0 <= x <= HX1): continue
                d = max(x0 - x, x - x1 - 1, z0 - z, z - z1 - 1, 0)
                k = max(0, 1 - d / 3.5)
                hm[z][x] = hm[z][x] * (1 - k) + hh * k
        for z in range(z0 - 1, z1 + 2):
            for x in range(x0 - 1, x1 + 2): c.g[z][x] = ';'
        return hh
    flat(44, 28, 48, 31); c.deco.append(('cabin', 46.5, 30, 0, 1.0)); c.deco.append(('woodpile', 49.6, 30.5, 0.3, 1.0))
    flat(8, 41, 11, 44); c.deco.append(('lookout', 10, 43, 0, 1.0))
    flat(24, 53, 27, 56); c.deco.append(('radiomast', 26, 55, 0, 1.0))
    # duże deco zajmują kafle (kolizja)
    # ---- wiadukt autostrady: z Ashland/Roosevelt na zachód, nad hutą i bocznicą, potem w stronę gór
    c.path('H', [(90.5, 146.5, 0.02), (82, 146.4, 0.05), (72, 145, 1.4), (62, 142, 3.2), (50, 139, 3.6), (38, 136, 3.6), (26, 131, 3.2), (18, 126, 1.6), (14, 120, 0.05), (13.2, 114, 0.02)])
    c.path('R', [(x, z, 0) for x, z in mtn[:-1]] + [(13.2, 114, 0)])
    # Outer Drive: autostrada nad jeziorem, wiadukt nad rzeką i dokami
    c.path('H', [(300.5, 24.5, 0.02), (304, 27, 0.02), (306, 34, 0.02), (306.5, 44, 0.8), (306.5, 54, 3.4), (306.5, 66, 3.9), (306.5, 78, 3.9), (307, 88, 2.4), (308, 97, 0.3), (308.5, 106, 0.02), (307, 113, 0.02), (302.5, 115.5, 0.02)])
    c.path('H', [(302.5, 115.5, 0.02), (307, 118, 0.02), (309, 126, 0.02), (307.5, 140, 0.02), (305, 155, 0.02), (304.5, 167, 0.02), (302, 174, 0.02), (300.5, 176.5, 0.02)])
    # końce ulic na wschodzie jako węzły
    for (x, z) in ((300.5, 24.5), (302.5, 115.5), (300.5, 176.5), (13.2, 114)):
        c.nodes.append(dict(x=x, z=z, hx=2.0, hz=2.0, light=0))
    def link(a, b, typ, pi=None): c.edges.append(dict(a=c.node_at(*a), b=c.node_at(*b), typ=typ, pts=pi))
    link((270.5, 24.5), (300.5, 24.5), 'M'); link((270.5, 115.5), (302.5, 115.5), 'S'); link((270.5, 176.5), (300.5, 176.5), 'M')
    # Kinzie do bramy doków: ślepy koniec ulicy (bez niego nawigacja prowadziła na estakadę nad dokami)
    c.nodes.append(dict(x=316.0, z=61.5, hx=0.3, hz=0.3, light=0)); link((270.5, 61.5), (316.0, 61.5), 'S')
    link((90.5, 146.5), (13.2, 114), 'H', 0); link((90.5, 24.5), (13.2, 114), 'R', 1)
    link((300.5, 24.5), (302.5, 115.5), 'H', 2); link((302.5, 115.5), (300.5, 176.5), 'H', 3)
    # pas pod drogami krzywoliniowymi: usuń przeszkody
    c.pathtiles = set()
    for p in c.paths:
        hw = 4.6 if p['typ'] == 'H' else 2.2
        for (x, z, h) in catmull(p['pts'], 0.5):
            for zz in range(int(z - hw - 1), int(z + hw + 2)):
                for xx in range(int(x - hw - 1), int(x + hw + 2)):
                    if 0 <= xx < W and 0 <= zz < H and math.hypot(xx + 0.5 - x, zz + 0.5 - z) < hw + 0.7:
                        t = c.g[zz][xx]
                        if h < 2.4 and t in 'TNZ^XkL': c.g[zz][xx] = '"' if x > 200 else ';' if zz < 112 else 'l'
                        if h < 1.9 and p['typ'] == 'H': c.pathtiles.add((xx, zz))
    # ================================================================ kolejka „L”
    c.rails.append([(201.5, 26), (201.5, 190)])
    c.rails.append([(88, 98.5), (262, 98.5)])
    c.rails.append([(251.5, 98.5), (251.5, 146.5), (201.5, 146.5)])
    c.stations += [(201.5, 36, 0, 'Grand'), (201.5, 121, 0, 'Quincy'), (201.5, 181, 0, 'Chinatown'), (94, 98.5, 1, 'Ashland'),
                   (156, 98.5, 1, 'Halsted'), (237, 98.5, 1, 'State/Lake'), (228, 146.5, 2, 'Roosevelt')]
    # ================================================================ wejścia, posiadłości
    c.doors = {}
    def door(name, x, z):
        assert c.g[z][x] in 'UD', (name, x, z, c.g[z][x])
        c.g[z][x] = 'D'; c.doors[name] = (x, z)
    def find_front(x0, x1, z, dz):
        """kafel ściany, przed którym jest chodnik"""
        for x in range(x0, x1):
            if c.g[z][x] == 'U' and c.g[z + dz][x] == ',' and c.g[z][x - 1] == 'U' and c.g[z][x + 1] == 'U': return x
        raise AssertionError((x0, x1, z))
    x = find_front(120, 142, 171, 1); door('browar', x, 171)
    x = find_front(152, 163, 142, 1); door('halsted', x, 142)
    x = find_front(220, 225, 129, 1); door('loop', x, 129)
    c.g[188][284] = 'D'; c.doors['willa'] = (284, 188)
    c.rect(277, 188, 283, 188, '/', '"'); c.rect(277, 189, 283, 189, '/', '"T')
    door('policja', 176, 111); door('szpital', 158, 150); door('salon', 263, 159); door('garaz', 241, 181)
    door('ratusz', 212, 129)
    door('pracownia', 131, 111); door('dworzec', 215, 150); door('huta', 75, 161)
    # ================================================================ latarnie, drzewa uliczne, zaparkowane auta
    def near(x, z, chars, r=1):
        return any(c.g[z + dz][x + dx] in chars for dz in range(-r, r + 1) for dx in range(-r, r + 1) if 0 <= z + dz < H and 0 <= x + dx < W)
    inpart = lambda x, z: any(ox <= x < ox + w and oz <= z < oz + h for (ox, oz, w, h) in c.parts.values())
    for s in c.streets:
        sw, rw = STREET[s['typ']]
        tot = 2 * sw + rw
        every = 9 if s['typ'] in 'MB' else 11
        for i, t in enumerate(range(s['a'] + 4, s['b'] - 3)):
            for side in (0, 1):
                k = sw - 1 if side == 0 else sw + rw
                px_, pz_ = (s['pos'] + k, t) if s['ax'] == 'NS' else (t, s['pos'] + k)
                if inpart(px_, pz_) or c.g[pz_][px_] != ',': continue
                crossing = near(px_, pz_, '.+', 1) and sum(c.g[pz_ + dz][px_ + dx] in '.+' for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= pz_ + dz < H and 0 <= px_ + dx < W) > 1
                if crossing or near(px_, pz_, 'LJ*'): continue
                off = (i + side * (every // 2))
                if off % every == 0: c.g[pz_][px_] = 'L'
                elif s['typ'] in 'B' and off % 5 == 2: c.g[pz_][px_] = 'T'
                elif s['typ'] in 'M' and kindzone(px_, pz_) == 'res' and off % 6 == 3: c.g[pz_][px_] = 'T'
        # parkowanie przy krawężniku: ulice M mają pas postojowy; S — rzadko, przy budynkach
        for t in range(s['a'] + 5, s['b'] - 5):
            for side in (0, 1):
                if s['typ'] not in 'MNS': continue
                k = sw if side == 0 else sw + rw - 1
                px_, pz_ = (s['pos'] + k, t) if s['ax'] == 'NS' else (t, s['pos'] + k)
                if inpart(px_, pz_) or c.g[pz_][px_] != '.': continue
                if s['typ'] in 'NS': continue
                # nie na skrzyżowaniach
                if any(abs(px_ + 0.5 - n['x']) < n['hx'] + 4.5 and abs(pz_ + 0.5 - n['z']) < n['hz'] + 4.5 for n in c.nodes): continue
                if (px_ * 31 + pz_ * 17 + (px_ * pz_) % 13) % 11 == 0: c.g[pz_][px_] = 'c'
    # ogrodzenia podwórek domków i parku
    c.fences.append((277, 84, 277, 111, 1)); c.fences.append((277, 119, 277, 171, 1))
    # resztki '#': za torami i przy granicach
    for z in range(H):
        for x in range(W):
            if c.g[z][x] == '#':
                c.g[z][x] = 'l' if x < 180 and z > 199 else ':' if 90 < x < 277 else ';'
    # granice świata
    for x in range(W):
        for z in (0, H - 1):
            if c.g[z][x] not in '~': c.g[z][x] = 'x'
    for z in range(H): c.g[z][0] = 'x'
    c.hm, c.hmr = hm, (HX0, HZ0, HX1, HZ1)
    # ================================================================ regiony (najpierw dokładne)
    R = c.regions
    def region(rid, x, z, w, h, name, music, district, ambient='street', rain=0, entry=None):
        R.append((rid, x, z, w, h, name, music, district, ambient, rain, entry))
    region('polonia', PX, MZ, 34, 11, 'Polonia — Back of the Yards', 'polonia', 2, rain=1, entry=(31, 5, 'left'))
    region('italia', IX, MZ, 36, 11, 'Mała Italia — Taylor Street', 'italia', 1, entry=(26, 6, 'left'))
    region('doki', 318, 54, 30, 14, 'Doki u ujścia rzeki', 'doki', 3, 'harbor', rain=1, entry=(1, 6, 'right'))
    region('chinatown', 206, 190, 30, 11, 'Chinatown', 'chiny', 5, entry=(2, 5, 'right'))
    region('levee', 95, 168, 70, 25, 'Levee — Cermak Road', 'akcja', 8, entry=(35, 9, 'right'))
    region('policja', 174, 101, 6, 12, 'Komenda Policji', 'noc', 0, entry=(2, 11, 'up'))
    region('loop', 190, 80, 74, 86, 'Śródmieście — Loop', 'noc', 4, entry=(20, 35, 'right'))
    region('michigan', 264, 65, 13, 134, 'Michigan Avenue', 'noc', 0, entry=(2, 60, 'down'))
    region('grantpark', 277, 84, 41, 88, 'Grant Park', 'italia', 0, entry=(6, 48, 'right'))
    region('outerdrive', 301, 24, 17, 152, 'Outer Drive — autostrada nad jeziorem', 'noc', 0, entry=(4, 91, 'down'))
    region('lincolnpark', 277, 0, 41, 58, 'Lincoln Park', 'italia', 0, entry=(3, 34, 'right'))
    region('villa', 277, 172, 41, 50, 'Kenwood — wille nad jeziorem', 'italia', 0, entry=(3, 17, 'right'))
    region('stockyards', 0, 172, 86, 52, 'Union Stock Yards', 'doki', 0, 'harbor', entry=(16, 5, 'down'))
    region('huta', 0, 112, 86, 60, 'South Works — huta i gazownia', 'doki', 0, 'harbor', entry=(50, 60, 'down'))
    region('lotnisko', 0, 224, 86, 64, 'Lotnisko Miejskie', 'noc', 0, entry=(74, 6, 'down'))
    region('hawthorne', 95, 224, 70, 42, 'Tor wyścigów Hawthorne', 'italia', 0, entry=(37, 9, 'down'))
    region('whitecity', 190, 224, 36, 42, 'White City — wesołe miasteczko', 'italia', 0, entry=(21, 8, 'down'))
    region('jackson', 277, 222, 41, 64, 'Jackson Park', 'italia', 0, entry=(5, 26, 'right'))
    region('gory', 0, 0, 86, 112, 'Wzgórza Palos', 'polonia', 0, entry=(76, 24, 'left'))
    region('northside', 165, 0, 112, 68, 'North Side', 'noc', 6, entry=(35, 24, 'right'))
    region('cicero', 86, 0, 9, 288, 'Ashland Avenue (do Cicero)', 'noc', 7, entry=(4, 130, 'down'))
    region('halsted', 165, 80, 15, 208, 'Halsted Street', 'noc', 0, entry=(4, 40, 'down'))
    region('bungalowy', 95, 0, 70, 68, 'Dzielnica bungalowów', 'polonia', 0, entry=(20, 24, 'down'))
    region('southside', 86, 166, 191, 122, 'South Side', 'noc', 0, entry=(119, 10, 'down'))
    return c


def kindzone(x, z):
    return 'res' if (95 <= x < 165 and z < 58) or x >= 248 and z > 180 else ''


def emit(c):
    """linie opisu mapy (przed blokiem tiles)"""
    L = []
    for s in c.streets:
        L.append('street %s %s %d %d %d "%s"' % (s['ax'], s['typ'], s['pos'], s['a'], s['b'], s['name']))
    for p in c.paths:
        # dwa rekordy na linię to za dużo tokenów: punkty w osobnych liniach
        L.append('path %s %d' % (p['typ'], len(p['pts'])))
        for (x, z, h) in p['pts']: L.append('pt %s %s %s' % (fmt(x), fmt(z), fmt(h)))
    for n in c.nodes: L.append('node %s %s %s %s %d' % (fmt(n['x']), fmt(n['z']), fmt(n['hx']), fmt(n['hz']), n['light']))
    for e in c.edges: L.append('edge %d %d %s %d' % (e['a'], e['b'], e['typ'], -1 if e['pts'] is None else e['pts']))
    for b in c.blds: L.append('b %d %d %d %d %d %d %d %d %d' % b)
    for r in c.rails:
        L.append('rail %d' % len(r))
        for (x, z) in r: L.append('pt %s %s 0' % (fmt(x), fmt(z)))
    for (x, z, r, n) in c.stations: L.append('station %s %s %d "%s"' % (fmt(x), fmt(z), r, n))
    for (k, x, z, yaw, s) in c.deco: L.append('deco %s %s %s %s %s' % (k, fmt(x), fmt(z), fmt(yaw), fmt(s)))
    for f in c.fences: L.append('fence %d %d %d %d %d' % f)
    for (k, x, z, w, h) in c.areas: L.append('area %s %d %d %d %d' % (k, x, z, w, h))
    x0, z0, x1, z1 = c.hmr
    L.append('hmap %d %d %d %d' % (x0, z0, x1 - x0 + 1, z1 - z0 + 1))
    A = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz()'
    for row in c.hm:
        s = ''
        for h in row:
            v = max(0, min(4095, int(round(h * 200))))
            s += A[v >> 6] + A[v & 63]
        # wiersz dzielimy na kawałki po 100 znaków (limit linii parsera)
        for i in range(0, len(s), 100): L.append('h %s' % s[i:i + 100])
    return L
