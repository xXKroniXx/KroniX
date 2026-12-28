# Generator map 3D dla KroniX: Rodzina -> data/10_mapy.txt (uruchom: python3 tools/maps.py)
import sys
import os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', '10_mapy.txt')
SOLID = set('RWwGaD#gijMQxzn' + 'XkthbSPVdeBufAYFIm' + '12345678' + '~Tp' + 'L' + 'cC' + 'OUN^')
maps = []

def grid(w, h, fill):
    return [[fill] * w for _ in range(h)]

def put(g, x, y, s):
    for i, ch in enumerate(s):
        g[y][x + i] = ch

def rect(g, x0, y0, x1, y1, ch):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            g[y][x] = ch

def border(g, ch):
    h, w = len(g), len(g[0])
    for x in range(w):
        g[0][x] = ch; g[h - 1][x] = ch
    for y in range(h):
        g[y][0] = ch; g[y][w - 1] = ch

def add(mid, props, g, ents):
    rows = [''.join(r) for r in g]
    w = len(rows[0])
    for r in rows:
        assert len(r) == w, (mid, r)
    # kontrola: npc/mob/event na podłodze
    for e in ents:
        t = e.split()
        if t[0] in ('npc', 'mob', 'event'):
            x, y = int(t[2] if t[0] == 'npc' else t[1]), int(t[3] if t[0] == 'npc' else t[2])
            if rows[y][x] in SOLID:
                print('UWAGA %s: %s stoi na "%s"' % (mid, e, rows[y][x]), file=sys.stderr)
    maps.append((mid, props, rows, ents))

# ------------------------------------------------------------------ mieszkanie Vitale
g = grid(10, 7, '_')
border(g, 'i')
put(g, 0, 0, 'iiiiiiiiii')
put(g, 1, 1, 'Bd_3i5f7')
put(g, 1, 2, '_____rr_')
put(g, 1, 3, 'u_t__rr_')
put(g, 1, 4, '6______2')
put(g, 1, 5, '8______1')
put(g, 0, 6, 'iiiiDiiiii')
add('dom', ['ambient room', 'name "Mieszkanie Vitale"', 'music polonia', 'night 120', 'interior 1.5', 'bg wood'], g, [
    'npc mama 7 3 mama left s_mama',
    'obj zdjecie 3 3 papers down s_zdjecie',
    'npc lucia_d 3 4 lucia up - if _SC_MAMA_LUCIA',
    'nocleg',
    'obj radio_dom 2 1 radio down s_dom_radio',
    'warp 4 6 polonia 5 2 down',
])

# ------------------------------------------------------------------ Polonia (ulica)
W_, H_ = 34, 11
g = grid(W_, H_, '.')
for x in range(W_):
    g[0][x] = 'R'; g[1][x] = 'R'; g[9][x] = 'R'; g[10][x] = 'R'
put(g, 0, 1, 'RRRRwDwRRRRRGGaDaGGRRRRRRRwwDwwRRR')
put(g, 0, 9, 'RRRRRRRRWDWRRRRRRRRRRwwDwwRRRRRRRR')
for y in (2, 3, 7, 8):
    for x in range(1, W_ - 1):
        g[y][x] = ','
    g[y][0] = 'R'; g[y][W_ - 1] = 'R'
for y in (4, 5, 6):
    g[y][0] = 'R'
for x in range(1, W_):
    g[5][x] = '-'
for x, y in ((12, 2), (25, 2), (12, 8), (28, 8)):
    g[y][x] = 'L'
for x, y in ((3, 8), (21, 8)):
    g[y][x] = 'T'
g[4][9] = 'c'; g[6][6] = 'c'; g[6][17] = 'C'; g[4][24] = 'c'
g[3][30] = 'X'; g[3][31] = 'k'; g[7][2] = 'k'
add('polonia', ['name "Polonia — Back of the Yards"', 'music polonia', 'night 120', 'rain 1', 'district 2', 'entry 31 5 left'], g, [
    'warp 5 1 dom 4 5 up',
    'warp 15 1 piekarnia 5 5 up',
    'warp 33 4 italia 1 5 right', 'warp 33 5 italia 1 5 right', 'warp 33 6 italia 1 5 right',
    'npc bronek 26 3 bronek down s_bronek',
    'npc menel 4 7 menel up s_menel wander',
    'npc robotnik 18 7 robotnik up s_robotnik wander',
    'npc zoska 7 8 zoska up s_zoska',
    'npc nico_p 16 3 nico down s_nico_polonia if PIEKARNIA_OK ifnot NICO_POZNANY',
])

# ------------------------------------------------------------------ piekarnia
g = grid(12, 8, '_')
border(g, 'Q')
put(g, 1, 1, 'bbbbb_SSS_')
put(g, 2, 4, 'X')
put(g, 7, 4, 't')
put(g, 9, 4, 'k')
put(g, 0, 7, 'QQQQQDQQQQQQ')
add('piekarnia', ['ambient room', 'name "Piekarnia Wiśniewskiego"', 'music polonia', 'night 120', 'interior 1.6', 'bg wood'], g, [
    'warp 5 7 polonia 15 2 down',
    'npc piekarz 3 2 piekarz down s_piekarz',
    'npc zb1 4 3 sal down - if MISJA_PIEKARNIA ifnot PIEKARNIA_OK',
    'npc zb2 6 3 zbir2 down - if MISJA_PIEKARNIA ifnot PIEKARNIA_OK',
])

# ------------------------------------------------------------------ Mała Italia
W_, H_ = 36, 11
g = grid(W_, H_, '.')
put(g, 0, 0, 'R' * W_)
put(g, 0, 1, 'RRRwwwGaDaGwwwRRRRRgggDgggRRRRwGDGwR')
put(g, 0, 9, 'RRRRRwwGDGwwRRRRRRRRRRRRwwaDawwRRRRR')
put(g, 0, 10, 'R' * W_)
for y in (2, 3, 7, 8):
    for x in range(1, W_ - 1):
        g[y][x] = ','
    g[y][0] = 'R'; g[y][W_ - 1] = 'R'
for y in (4, 5, 6):
    g[y][W_ - 1] = 'R'
for x in range(0, W_ - 1):
    g[5][x] = '-'
for x, y in ((4, 3), (17, 3), (30, 3), (14, 7), (22, 8)):
    g[y][x] = 'L'
for x, y in ((2, 8), (19, 8), (34, 8)):
    g[y][x] = 'T'
g[4][10] = 'c'; g[4][21] = 'c'; g[6][32] = 'C'; g[6][14] = 'c'
g[2][12] = 't'; g[2][13] = 't'
add('italia', ['name "Mała Italia"', 'music italia', 'night 120', 'district 1', 'entry 26 6 left'], g, [
    'warp 0 4 polonia 32 5 left', 'warp 0 5 polonia 32 5 left', 'warp 0 6 polonia 32 5 left',
    'warp 8 1 trattoria 6 8 up',
    'warp 22 1 kosciol 7 11 up',
    'warp 32 1 sklep 4 5 up',
    'npc nico 9 2 nico down s_nico if DON_POZNANY ifnot DON_NIE_ZYJE',
    'npc luigi 8 8 pan up s_luigi',
    'npc rosa 12 7 pani up s_rosa',
    'npc paddy 27 8 paddy up s_paddy',
    'npc santo 31 7 santo up s_santo if DON_POZNANY ifnot SANTO_OUT',
    'npc kierowca2 31 7 mafioso up s_tony if SANTO_OUT',
    'npc gino_u 31 3 gino down s_gino_ulica if M_DOKI',
    'npc lucia_u 3 2 lucia down s_lucia_klucz if M_PRACOWNIA',
    'npc nico_u 10 3 nico down s_nico_auto if M_BROWAR',
    'npc nico_w 10 3 nico down s_nico_auto if M_POSCIG',
    'npc gliniarz 20 2 gliniarz down s_gliniarz wander',
    'npc pani2 25 7 pani up s_przechodzien wander',
    'npc parada1 15 3 flapper down - dance if _S_K_BALBO',
    'npc parada2 16 3 pan down - dance if _S_K_BALBO',
    'npc parada3 18 7 pani up - dance if _S_K_BALBO',
    'npc parada4 19 7 pan up - dance if _S_K_BALBO',
    'npc parada5 11 3 muzyk down - play if _S_K_BALBO',
    'npc parada6 12 3 muzyk down - play if _S_K_BALBO',
    'npc ksiadz_p 16 7 ksiadz up - if _S_K_BALBO',
    'npc babcia_p 15 2 mama down - if _S_K_BALBO',
])

# ------------------------------------------------------------------ sklep Gina (broń)
g = grid(10, 7, '_')
border(g, 'i')
put(g, 1, 1, 'uuSSSuu_')
put(g, 1, 3, '_bbbbb__')
put(g, 0, 6, 'iiiiDiiiii')
add('sklep', ['name "Sklep z narzędziami Gina"', 'music italia', 'night 120', 'interior 1.5', 'bg wood'], g, [
    'warp 4 6 italia 32 2 down',
    'npc gino 4 2 gino down s_gino',
])

# ------------------------------------------------------------------ trattoria (kwatera)
g = [list(r) for r in [
    'jjjjjjjjjjjjjjjjjjjjjj',
    'jSSSSqqqqqqqqqjuuuuuuj',
    'jqqqqqqqqqqqqqjrrrrrrj',
    'jbbbbqqtqqqtqqjrrdddrj',
    'jqqqqqqqqqqqqqjrrrrrrj',
    'jqqqqqqtqqqtqqqrrrrrrj',
    'jqqqqqqqqqqqqqjrrrrrrj',
    'jPqqqqqtqqqtqqjrrrrfrj',
    'jqqqqqqqqqqqqqjjjjjjjj',
    'jjjjjjDjjjjjjjjjjjjjjj']]
add('trattoria', ['ambient crowd', 'name "Trattoria Bella Napoli"', 'music italia', 'night 120', 'interior 1.8'], g, [
    'warp 6 9 italia 8 2 down',
    'npc don 18 2 don down s_don ifnot DON_NIE_ZYJE',
    'npc fabrizio 16 5 fabrizio right s_fabrizio if DON_POZNANY ifnot FABRIZIO_OUT ifnot MISJA_URODZINY',
    'npc fabrizio_u 11 2 fabrizio down s_fabrizio if MISJA_URODZINY ifnot STRZELANINA',
    'npc fabrizio_r 18 2 fabrizio down - if _SC_RADA',
    'npc nico_r 16 5 nico right - if _SC_RADA',
    'npc lucia_r 19 5 lucia left - if _SC_RADA',
    'npc fabrizio_s 18 2 fabrizio down s_fabrizio_szef if DON_NIE_ZYJE ifnot FABRIZIO_OUT ifnot _SC_RADA',
    'npc kelner 2 2 kelner down s_kelner',
    'npc lucia 10 6 lucia left s_lucia ifnot _S_K_LUCIA_KSIEGI ifnot _S_K_ZAMACH',
    'npc nico_hq 8 4 nico down s_nico_hq if SZEF if NICO_ZYJE ifnot _S_K_NICO',
    'npc bronek_hq 12 7 bronek up s_bronek_hq if SZEF if BRONEK ifnot _S_K_BRONEK',
    'npc kane 5 6 kane right s_kane if MISJA_URODZINY ifnot STRZELANINA',
    'npc nico_g 6 2 nico down s_nico_gosc if MISJA_URODZINY ifnot STRZELANINA',
    'npc gosc1 9 2 pan down s_gosc if MISJA_URODZINY ifnot STRZELANINA',
    'npc gosc2 12 4 pani left s_gosc if MISJA_URODZINY ifnot STRZELANINA',
    'obj ksiega 18 3 ledger up s_ksiega if SZEF',
    'npc lucia_f 16 3 lucia right - if _SC_RADA_L',
    'npc lucia_o 16 3 lucia right - if _S_K_LUCIA_KSIEGI',
    'npc bronek_o 16 3 bronek right - if _S_K_BRONEK',
    'npc gino_o 16 3 gino right - if _S_K_SZCZUR',
    'npc kessler_o 16 3 kessler right - if _S_K_KESSLER2',
    'npc agent_o1 15 2 agent down - if _S_K_KESSLER2',
    'npc agent_o2 19 5 agent left - if _S_K_KESSLER2',
    'npc nico_o 16 3 nico right - if _S_K_NICO',
    'npc kessler_t 8 5 kessler left - sit if _S_K_KESSLER',
    'npc lucia_z 11 4 lucia left - sit if _S_K_ZAMACH',
])

# ------------------------------------------------------------------ kościół św. Rocha
g = [list(r) for r in [
    '###############',
    '#_____AAA_____#',
    'g_____________g',
    '#_hhhh___hhhh_#',
    'g_____________g',
    '#_hhhh___hhhh_#',
    'g_____________g',
    '#_hhhh___hhhh_#',
    'g_____________g',
    '#_hhhh___hhhh_#',
    'g_____________g',
    '#_____________#',
    '#######D#######']]
add('kosciol', ['ambient church', 'name "Kościół św. Rocha"', 'music kosciol', 'night 120', 'interior 2.6', 'bg stone'], g, [
    'warp 7 12 italia 22 2 down',
    'npc ksiadz 7 2 ksiadz down s_ksiadz',
    'npc lucia_k 5 4 lucia down s_lucia_pogrzeb if MISJA_POGRZEB ifnot POGRZEB_OK',
    'npc nico_k 9 4 nico down s_nico_pogrzeb if MISJA_POGRZEB ifnot POGRZEB_OK',
    'npc silvio_k 11 8 silvio up s_silvio if MISJA_POGRZEB ifnot POGRZEB_OK',
    'npc mama_k 2 10 mama up s_mama_pogrzeb if MISJA_POGRZEB ifnot POGRZEB_OK',
    'npc fabrizio_k 7 5 fabrizio down s_fabrizio_pogrzeb if MISJA_POGRZEB ifnot POGRZEB_OK',
    'npc babcia 3 6 mama down s_babcia',
    'npc lucia_c 7 4 lucia down - if _S_K_LUCIA',
])

# ------------------------------------------------------------------ doki
W_, H_ = 30, 14
g = grid(W_, H_, 'o')
for y in range(H_):
    g[y][0] = 'M'
    for x in range(22, 24): g[y][x] = '='
    for x in range(24, W_): g[y][x] = '~'
for x in range(22):
    g[0][x] = 'M'; g[H_ - 1][x] = 'M'
for y in (5, 6, 7):
    for x in range(24, W_): g[y][x] = '='   # molo
g[6][0] = 'o'; g[7][0] = 'o'; g[8][0] = 'o'   # brama na szerokość ulicy
for x, y in ((2, 2), (3, 2), (2, 3), (3, 3), (15, 2), (16, 2), (15, 3), (9, 10), (10, 10), (16, 9), (17, 9), (16, 10), (12, 4), (20, 11)):
    g[y][x] = 'X'
for x, y in ((7, 2), (8, 2), (19, 3), (5, 11), (6, 11), (13, 11), (21, 2)):
    g[y][x] = 'k'
g[6][8] = 'C'; g[6][9] = 'C'; g[10][3] = 'c'
for x, y in ((4, 5), (18, 5), (12, 12)):
    g[y][x] = 'L'
# pachołki stały w wodzie jak maszyny: usunięte
add('doki', ['ambient harbor', 'name "Doki nad rzeką"', 'music doki', 'night 120', 'rain 1', 'district 3', 'floors 2', 'entry 1 6 right'], g, [
    'warp 0 6 italia 30 6 left', 'warp 0 7 italia 30 6 left',
    'npc gino_d 12 6 gino left - if _SC_DOKI',
    'npc bosman 18 6 bosman left - if _SC_BOSMAN',
    'npc dokowiec 20 7 dokowiec left s_dokowiec wander',
    'npc mickey 18 7 mickey left - if _SC_MICKEY',
])

# ------------------------------------------------------------------ Chinatown
W_, H_ = 30, 11
g = grid(W_, H_, '.')
put(g, 0, 0, 'R' * W_)
put(g, 0, 1, 'RRaGaRRRaaDaaRRRRGGaDaGGRRRRRR')
put(g, 0, 9, 'RRRRGaGaGRRRRRRaGGGaRRRRRRRRRR')
put(g, 0, 10, 'R' * W_)
for y in (2, 3, 7, 8):
    for x in range(1, W_ - 1): g[y][x] = ','
    g[y][0] = 'R'; g[y][W_ - 1] = 'R'
for y in (4, 5, 6): g[y][W_ - 1] = 'R'
for x in range(0, W_ - 1): g[5][x] = '-'
for x, y in ((3, 2), (9, 2), (15, 2), (21, 2), (27, 2), (6, 8), (13, 8), (24, 8)):
    g[y][x] = 'L'
g[4][14] = 'c'; g[6][22] = 'c'
add('chinatown', ['name "Chinatown"', 'music chiny', 'night 120', 'district 5', 'entry 2 5 right'], g, [
    'warp 0 4 italia 30 6 left', 'warp 0 5 italia 30 6 left', 'warp 0 6 italia 30 6 left',
    'warp 10 1 herbaciarnia 6 7 up',
    'npc straz_t 11 2 triada down s_straz_triady',
    'npc chinka 18 7 pani up s_przechodzien wander',
    'npc sprzedawca 20 2 triada down s_sprzedawca',
])

g = [list(r) for r in [
    'zzzzzzzzzzzzzz',
    'z__j_______j_z',
    'z_t____d_____z',
    'z_____rrr____z',
    'z_t___rrr__t_z',
    'z_____rrr____z',
    'z_t__________z',
    'z____________z',
    'zzzzzzDzzzzzzz']]
add('herbaciarnia', ['ambient crowd', 'name "Herbaciarnia Złoty Smok"', 'music chiny', 'night 120', 'interior 1.7'], g, [
    'warp 6 8 chinatown 10 2 down',
    'npc lee 7 1 lee down s_lee ifnot _S_K_LEE',
    'npc lee_k 7 4 lee down - sit if _S_K_LEE',
    'npc tri1 4 2 triada down s_straz_triady',
    'npc tri2 10 2 triada down s_straz_triady',
])

# ------------------------------------------------------------------ browar Russo (Levee)
W_, H_ = 28, 16
g = grid(W_, H_, 'o')
border(g, 'M')
for x, y in ((4, 3), (7, 3), (10, 3), (4, 7), (7, 7), (10, 7)):
    g[y][x] = 'V'
for x in range(15, 26):
    g[8][x] = 'M'
g[8][19] = 'o'; g[8][20] = 'o'
for x, y in ((16, 3), (17, 3), (16, 4), (22, 2), (23, 2), (22, 3), (3, 12), (4, 12), (12, 11), (13, 11), (18, 12), (24, 12), (24, 11)):
    g[y][x] = 'X'
for x, y in ((19, 4), (20, 4), (25, 5), (8, 12), (9, 12), (15, 13), (20, 13)):
    g[y][x] = 'k'
g[11][6] = 'C'; g[11][7] = 'C'
g[15][13] = 'o'; g[15][14] = 'o'
add('browar', ['ambient warehouse', 'name "Levee — browar Russo"', 'music akcja', 'night 120', 'interior 2.4', 'district 8', 'entry 13 14 up'], g, [
    'warp 13 15 italia 30 6 left', 'warp 14 15 italia 30 6 left',
    'npc nico_b 12 13 nico up - if _SC_BROWAR',
    'npc robotnik_b 21 12 robotnik left s_robotnik_browar if BROWAR_OK',
])

# ------------------------------------------------------------------ lokale Rodziny (wizyty z Księgi, sceny kroniki)
# klub jazzowy Blue Moon
W_, H_ = 22, 15
g = grid(W_, H_, 'r')
border(g, 'z')
rect(g, 1, 1, 20, 3, 'y')
rect(g, 5, 4, 16, 6, 'q')
g[2][3] = 'P'
for x, y in ((2, 5), (2, 8), (2, 11), (6, 8), (13, 8), (6, 11), (14, 11), (19, 5)):
    g[y][x] = 't'
for y in range(8, 12):
    g[y][17] = 'b'; g[y][20] = 'S'
g[13][1] = 'p'; g[13][20] = 'p'; g[1][1] = 'p'; g[1][20] = 'p'
g[14][10] = 'D'
add('klub', ['ambient crowd', 'name "Blue Moon — klub jazzowy"', 'music bar', 'night 120', 'interior 2.0', 'entry 10 12 up'], g, [
    'event 10 13 w_wyjscie',
    'npc pianista 3 3 muzyk up w_muzyk play',
    'obj kontrabas 7 2 upbass down -',
    'npc basista 7 3 muzyk down w_muzyk play',
    'obj perkusja 13 2 drums down -',
    'npc perkusista 13 3 muzyk down w_muzyk play',
    'npc trebacz 16 3 muzyk down w_muzyk play',
    'obj mikrofon 10 3 mic down -',
    'npc dolores 10 2 dolores down w_dolores',
    'npc tan1 7 5 flapper right w_tancerka dance',
    'npc tan2 8 5 pan left w_bywalec dance',
    'npc tan3 12 4 pani down w_tancerka dance',
    'npc tan4 13 5 pan up w_bywalec dance',
    'npc tan5 10 6 flapper up w_tancerka dance',
    'npc gosc_k1 3 5 pan left w_bywalec sit',
    'npc gosc_k2 3 8 pani left w_bywalec sit',
    'npc gosc_k3 7 8 pan left w_bywalec sit',
    'npc gosc_k4 12 8 flapper right w_tancerka sit',
    'npc gosc_k5 5 11 pan right w_bywalec sit',
    'npc gosc_k6 15 11 pani left w_bywalec sit',
    'npc barman_k 19 9 barman left w_barman',
    'npc gosc_k7 16 10 pan right w_bywalec',
    'npc bramkarz_k 12 13 ochroniarz up w_bramkarz',
    'npc kierownik_k 18 13 lucky left w_kierownik',
    'npc lucia_k 11 11 lucia up - if _S_K_KLUB',
    'npc lucia_k2 11 11 lucia up - if _S_K_REPEAL',
    'npc kane_k 12 8 kane right - sit if _S_K_KANE',
    'npc kane_ochr 14 9 ochroniarz left - if _S_K_KANE',
    'npc nico_k 4 5 nico right - sit if _S_K_REPEAL if _NICO_JEST',
    'npc bronek_k 18 10 bronek left - if _S_K_REPEAL if BRONEK_ZOSTAL',
])

# melina za zakładem fryzjerskim
W_, H_ = 16, 11
g = grid(W_, H_, '_')
border(g, 'i')
for x in range(2, 9):
    g[1][x] = 'S'; g[3][x] = 'b'
g[1][13] = 'k'; g[1][14] = 'k'; g[2][14] = 'k'; g[5][14] = 'k'
g[7][14] = 'P'
for x, y in ((4, 6), (9, 6), (4, 8), (11, 8)):
    g[y][x] = 't'
g[10][8] = 'D'
add('melina', ['ambient crowd', 'name "Melina „U Fryzjera”"', 'music bar', 'night 120', 'interior 1.5', 'entry 8 8 up'], g, [
    'event 8 9 w_wyjscie',
    'npc barman_m 5 2 barman down w_barman',
    'npc pianista_m 13 7 muzyk right w_muzyk play',
    'npc gosc_m1 5 6 robotnik left w_bywalec sit',
    'npc gosc_m2 3 6 dokowiec right w_bywalec sit',
    'npc gosc_m3 10 6 pan left w_bywalec sit',
    'npc gosc_m4 12 8 flapper left w_tancerka sit',
    'npc gosc_m5 7 4 menel up w_pijak',
    'npc gosc_m6 3 4 marynarz up w_bywalec',
    'npc bramkarz_m 6 9 ochroniarz up w_bramkarz',
    'npc kierownik_m 10 4 mafioso down w_kierownik',
])

# kasyno na zapleczu
W_, H_ = 18, 12
g = grid(W_, H_, 'r')
border(g, 'j')
for x, y in ((4, 3), (13, 3), (4, 7)):
    g[y][x] = 't'
for x in range(13, 17):
    g[8][x] = 'b'
for x in range(13, 17):
    g[10][x] = 'S'
g[1][1] = 'p'; g[1][16] = 'p'
g[11][9] = 'D'
add('kasyno', ['ambient crowd', 'name "Kasyno „Złota Podkowa”"', 'music bar', 'night 120', 'interior 1.7', 'entry 9 9 up'], g, [
    'event 9 10 w_wyjscie',
    'obj ruletka 9 3 roulette down -',
    'npc krupier 9 2 kelner down w_krupier',
    'npc gracz1 8 4 pan up w_gracz',
    'npc gracz2 10 4 pani up w_gracz',
    'npc gracz3 3 3 pan right w_gracz sit',
    'npc gracz4 5 3 lucky left w_gracz sit',
    'npc gracz5 12 3 pan right w_gracz sit',
    'npc gracz6 14 3 flapper left w_gracz sit',
    'npc gracz7 3 7 robotnik right w_gracz sit',
    'npc gracz8 5 7 pan left w_gracz sit',
    'npc barman_ka 15 9 barman up w_barman',
    'npc bramkarz_ka 7 10 ochroniarz up w_bramkarz',
    'npc kierownik_ka 11 7 mafioso down w_kierownik',
])

# biuro bukmachera
W_, H_ = 14, 9
g = grid(W_, H_, 'o')
border(g, 'Q')
for x in (3, 7, 10):
    g[2][x] = 'd'
g[1][12] = 'k'
g[8][7] = 'D'
add('bukmacher', ['ambient room', 'name "Biuro bukmacherskie „Pewniak”"', 'music bar', 'night 120', 'interior 1.5', 'entry 7 6 up'], g, [
    'event 7 7 w_wyjscie',
    'obj tablica 5 1 chalkboard down -',
    'obj radio_b 11 3 radio down -',
    'obj telefon_b 3 3 phone down -',
    'npc urzednik1 3 1 kelner down w_urzednik',
    'npc urzednik2 10 1 kelner down w_urzednik',
    'npc gracz_b1 4 4 robotnik up w_gracz',
    'npc gracz_b2 9 4 pan up w_gracz',
    'npc gracz_b3 11 5 dokowiec left w_gracz',
    'npc kierownik_b 7 1 lucky down w_kierownik',
])

# hala bokserska
W_, H_ = 20, 14
g = grid(W_, H_, 'o')
border(g, 'M')
rect(g, 8, 4, 10, 6, 'y')
for x in range(3, 17):
    if x < 7 or x > 11:
        g[9][x] = 'e'
for y in (3, 5, 7):
    g[y][3] = 'e'; g[y][15] = 'e'
g[1][1] = 'k'; g[1][2] = 'X'; g[1][17] = 'X'; g[12][17] = 'k'
g[13][9] = 'D'
add('hala', ['ambient warehouse', 'name "Hala bokserska na Halsted"', 'music walka', 'night 120', 'interior 2.6', 'entry 9 11 up'], g, [
    'event 9 12 w_wyjscie',
    'obj ring 9 5 boxring down -',
    'npc bokser_h1 8 5 bokser right w_bokser dance',
    'npc bokser_h2 10 5 bokser2 left w_bokser dance',
    'npc sedzia 9 4 kelner down w_bywalec',
    'npc kibic1 4 8 robotnik up w_kibic',
    'npc kibic2 5 8 dokowiec up w_kibic',
    'npc kibic3 13 8 pan up w_kibic',
    'npc kibic4 14 8 marynarz up w_kibic',
    'npc kibic5 4 4 robotnik right w_kibic',
    'npc kibic6 14 6 pan left w_kibic',
    'npc trener 12 10 feliks up w_trener',
    'npc kierownik_h 6 10 lucky up w_kierownik',
])

# ------------------------------------------------------------------ mapy akcji (tycoon)
# zaułek
W_, H_ = 28, 16
g = grid(W_, H_, ':')
border(g, 'W')
for y in range(1, H_ - 1):
    g[y][1] = 'R'; g[y][W_ - 2] = 'R'
for x in range(1, W_ - 1):
    g[1][x] = 'R'; g[H_ - 2][x] = 'R'
for x in range(2, 12): g[6][x] = 'W'
for x in range(16, 26): g[9][x] = 'W'
g[6][7] = ':'; g[9][21] = ':'
for x, y in ((4, 3), (5, 3), (9, 4), (20, 3), (21, 3), (14, 7), (6, 11), (7, 11), (18, 12), (24, 6), (12, 10)):
    g[y][x] = 'X'
for x, y in ((3, 8), (10, 8), (16, 5), (23, 11), (13, 13), (19, 7)):
    g[y][x] = 'k'
g[4][14] = 'c'; g[11][10] = 'C'; g[11][11] = 'C'
for x, y in ((8, 2), (22, 7), (15, 12)):
    g[y][x] = 'L'
for x in range(3, 8): g[13][x] = 'F'
add('op_ulica', ['name "Zaułek"', 'music akcja', 'night 140', 'rain 1', 'floors 4', 'entry 3 12 up'], g, [])

# magazyn
W_, H_ = 26, 18
g = grid(W_, H_, 'o')
border(g, 'M')
for x0 in (4, 10, 16):
    for y in range(3, 7): g[y][x0] = 'X'; g[y][x0 + 1] = 'X'
    for y in range(10, 14): g[y][x0] = 'X'; g[y][x0 + 1] = 'k'
for x, y in ((22, 3), (22, 4), (21, 8), (2, 8), (8, 8), (14, 8), (22, 14), (3, 15)):
    g[y][x] = 'k'
g[8][19] = 'V'; g[2][23] = 'V'
g[15][10] = 'C'; g[15][11] = 'C'
add('op_magazyn', ['ambient warehouse', 'name "Magazyn"', 'music akcja', 'night 120', 'interior 2.6', 'entry 2 15 up'], g, [])

# bank
g = [list(r) for r in [
    'QQQQQQQQQQQQQQQQQQQQQQQQ',
    'QIIIIIIIIIqqqqqqqqqqqQQQ',
    'QqqXqqqmqIqqqqqqqqqqqqQQ',
    'QqqqqqqqqIqqdqqqdqqqqqqQ',
    'QqmqqXqqqIqqqqqqqqqqqqqQ',
    'QIIIIqIIIIqqqqqqqqqqqqqQ',
    'Qqqqqqqqqqqqqqqqqqqqqq_Q',
    'Qbbbbbbbbbbbqqqbbbbbbb_Q',
    'Qqqqqqqqqqqqqqqqqqqqqq_Q',
    'QqqtqqqqqqqqqqqqqqqqtqqQ',
    'QqqqqqqqhhhhhqqqqqqqqqqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqQ',
    'QqqtqqqqhhhhhqqqqqqqtqqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqQ',
    'QQQQQQQQQQQDQQQQQQQQQQQQ']]
add('op_bank', ['ambient church', 'name "First National Bank"', 'music akcja', 'interior 2.4', 'entry 11 13 up'], g, [])

# rezydencja bossa
g = [list(r) for r in [
    'jjjjjjjjjjjjjjjjjjjjjjjjjj',
    'juuuurrrrrrjrrrrrrrrrrfrrj',
    'jrrrrrrrrrrjrrrrrrrrrrrrrj',
    'jrrrddrrrrrjrrttrrrrttrrrj',
    'jrrrrrrrrrrrrrrrrrrrrrrrrj',
    'jrrrrrrrrrrjrrrrrrrrrrrrrj',
    'jjjjjjrjjjjjjjjjjrjjjjjjjj',
    'jqqqqqqqqqqqqqqqqqqqqqqqqj',
    'jqqPqqqqqqqqqqqqqqqqqqqqqj',
    'jqqqqqqqtqqqqqqqtqqqqqqbbj',
    'jqqqqqqqqqqqqqqqqqqqqqqqqj',
    'jjjjjjjjqqqjjjjjjjjjjjjjjj',
    'jrrrrrrrqqqrrrrrrrrrrrrrrj',
    'jrrhhrrrrrrrrrrrrrrhhrrrrj',
    'jrrrrrrrrrrrrrrrrrrrrrrrrj',
    'jjjjjjjjjjjDjjjjjjjjjjjjjj']]
add('op_hq', ['ambient office', 'name "Rezydencja"', 'music boss', 'night 120', 'interior 1.9'], g, [])
for m in maps:
    if m[0] == 'op_hq':
        m[1].append('entry 9 14 up')

# ====================================================================== miejsca fabuły
g = [list(r) for r in [
    'iiiiiiiiiiii',
    'iSSuu__uSSSi',
    'i__________i',
    'i_dd____t__i',
    'i__________i',
    'iKKKK_____mi',
    'i__________i',
    'iBp_______pi',
    'iiiiiDiiiiii']]
add('pracownia', ['ambient room', 'name "Zakład zegarmistrzowski E. Vitale"', 'music noc', 'night 120', 'interior 1.6', 'bg wood'], g, [
    'warp 5 8 @pracownia',
    'obj zegar_sc 5 1 clock down s_zegar',
    'obj notatki 2 3 papers down s_notatki',
    'nocleg',
    'obj klepsydra 2 5 radio down s_dom_radio',
    'npc lucia_p 7 4 lucia left - if _SC_PRAC_LUCIA',
    'npc mama_p 7 5 mama left - if _SC_PRAC_MAMA',
])
g = [list(r) for r in [
    'QQQQQQQQQQQQQQQQQQQQQQQQQQQQ',
    'QqqqqqqqqqqqqqqqqqqKKKKKKKqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqqqqqQ',
    'QqqqqqqqqqqIqqqqqIqqqqqqqqqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqqqqqQ',
    'QqqeeqqeeqqqqqqqqqqeeqqeeqqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqqqqqQ',
    'QqqeeqqeeqqIqqqqqIqeeqqeeqqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqqqqqQ',
    'QqqeeqqeeqqqqqqqqqqeeqqeeqqQ',
    'QqqqqqqqqqqqqqqqqqqqqqqqqqqQ',
    'QqqqqqqqqqqIqqqqqIqqqqqqqqqQ',
    'QqXXqqqqqqqqqqqqqqqqqqqqXqqQ',
    'QpqqqqqqqqqqqqqqqqqqqqqqqqpQ',
    'QQQQQQQQQQQQQDDQQQQQQQQQQQQQ']]
add('dworzec', ['ambient church', 'name "Dworzec Dearborn"', 'music noc', 'night 120', 'interior 3.0', 'bg stone'], g, [
    'warp 13 14 @dworzec', 'warp 14 14 @dworzec',
    'obj skrytki1 2 1 lockers down -', 'obj skrytki2 3 1 lockers down -', 'obj skrytki3 4 1 lockers down s_skrytka', 'obj skrytki4 5 1 lockers down -', 'obj skrytki5 6 1 lockers down -',
    'npc kasjer 22 2 kelner down s_kasjer',
    'npc podrozny1 4 6 pan down s_podrozny', 'npc podrozny2 20 8 pani up s_podrozny', 'npc podrozny3 15 4 robotnik left s_podrozny wander', 'npc bagazowy 24 11 dokowiec left s_bagazowy',
    'npc gazeciarz 10 12 gazeciarz right s_gazeciarz',
])
W_, H_ = 36, 20
g = grid(W_, H_, 'o')
border(g, 'M')
for x in (6, 12, 18, 24): g[4][x] = 'V'; g[8][x] = 'V'
for x in (9, 15, 21): g[6][x] = 'I'
for x in range(27, 35): g[7][x] = 'M'
g[7][30] = 'o'
for x, y in ((2, 2), (3, 2), (2, 3), (4, 11), (5, 11), (10, 12), (16, 11), (17, 11), (23, 12), (28, 11), (29, 11), (29, 12), (33, 15), (32, 15), (7, 16), (8, 16), (24, 17)):
    g[y][x] = 'X'
for x, y in ((9, 2), (14, 2), (20, 11), (12, 15), (26, 14), (3, 15), (30, 17)): g[y][x] = 'k'
for x, y in ((28, 2), (29, 2), (33, 2)): g[y][x] = 'm'
g[19][17] = 'D'; g[19][18] = 'D'
add('huta', ['ambient warehouse', 'name "South Works — hala wielkiego pieca"', 'music akcja', 'night 120', 'interior 3.0'], g, [
    'warp 17 19 @huta', 'warp 18 19 @huta',
    'npc bronek_z 31 3 bronek left - sit if _SC_BRONEK',
])
g = [list(r) for r in [
    'QQQQQQQQQQQQQQQQQQQQQQQQQQ',
    'QooooooooQoSSSSoSSSSoooooQ',
    'QoddooddoQoooooooooooooomQ',
    'QooooooooQoSSSSoSSSSoooooQ',
    'QooooooooooooooooooooooomQ',
    'QoddooddoQoSSSSoSSSSoooooQ',
    'QooooooooQooooooooooooXXoQ',
    'QQQQoQQQQQoSSSSoSSSSoXXXoQ',
    'QoooooooooooooooooooooooQQ',
    'QoXooooooooooooooooooooooQ',
    'QQQQQQoQQQQQQQQoQQQQQQQoQQ',
    'QmmmoooQeoooooooooQooooooQ',
    'QoooooooooooooooooooooddoQ',
    'QoddoooQeooooooKKoQoooooeQ',
    'QQQQQQQQQQQQDQQQQQQQQQQQQQ']]
add('archiwum', ['ambient office', 'name "Komenda — archiwum"', 'music noc', 'night 140', 'interior 1.7'], g, [
    'warp 12 14 miasto 172 105 left',
    'obj sejf_a 24 1 safe left -',
])
g = [list(r) for r in [
    'jjjjjjjjjjjjjjjjjjjj',
    'jSSSuurrrrrfrrrSSSuj',
    'jrrrrrrrrrrrrrrrrrrj',
    'jrrrrrrrrrSrrdddrrrj',
    'jrhhhrrrrrSrrrrrrrrj',
    'jrrtrrrrrrrrrrrrrrpj',
    'jrhhhrrrrrrrrrrrrrrj',
    'jrrrrrSSrrrrrSrrrrrj',
    'jprrrrrrrrhhrSrhhrmj',
    'jrrrrrrrrrrrrrrrrrrj',
    'jjDjjjjjjjjjjjjjjjjj']]
add('gabinet', ['ambient office', 'name "Ratusz — gabinet Victora Kane\'a"', 'music biuro', 'night 120', 'interior 2.2'], g, [
    'warp 2 10 @ratusz',
    'npc kane_g 14 2 kane down - if _SC_KANE_GAB',
    'npc kane_go 11 4 ochroniarz down - if _SC_KANE_GAB',
])

# ====================================================================== MIASTO: jedna duża mapa
# Ulice dzielnic (polonia, italia, chinatown, doki) są wklejane w jedną siatkę Chicago i połączone
# alejami. Stare nazwy map stają się regionami (przesunięcie współrzędnych liczy silnik).
import random
random.seed(1933)

# ------------------------------------------------------------------ nieruchomości na sprzedaż
g = grid(9, 7, '_')
border(g, 'i')
put(g, 1, 1, 'Bd_3_12')
put(g, 1, 3, '6_t___5')
put(g, 1, 4, 'u_____f')
put(g, 1, 5, '8_____7')
put(g, 0, 6, 'iiiiDiiii')
add('mieszkanie', ['ambient room', 'name "Mieszkanie przy Halsted"', 'music noc', 'night 120', 'interior 1.5', 'bg wood'], g, [
    'nocleg',
    'obj radio_m 2 1 radio down s_dom_radio',
    'warp 4 6 @halsted',
])
g = grid(13, 9, '=')
border(g, 'j')
put(g, 1, 1, 'Bd_36_7uuu_')
put(g, 6, 3, 'rrrr_1')
put(g, 1, 4, 'P____rttr_2')
put(g, 6, 5, 'rrrr_b')
put(g, 1, 6, 'f_rr_______')
put(g, 1, 7, '7_45___p__8')
put(g, 0, 8, 'jjjjjjDjjjjjj')
add('apartament', ['ambient room', 'name "Apartament w Loopie"', 'music noc', 'night 120', 'interior 1.6', 'bg wood'], g, [
    'nocleg',
    'obj radio_a 2 1 radio down s_dom_radio',
    'obj gramofon_a 10 7 gramophone left s_dom_gramofon',
    'warp 6 8 @loop',
])
g = grid(15, 10, '=')
border(g, 'i')
put(g, 5, 1, 'i')
put(g, 5, 2, 'i')
put(g, 5, 3, 'i')
put(g, 5, 4, 'i')
put(g, 0, 5, 'iii_ii')
put(g, 1, 1, 'Bd_3')
put(g, 1, 2, '__rr')
put(g, 1, 3, 'u__6')
put(g, 6, 1, 'f___7uuu')
put(g, 6, 2, 'rr')
put(g, 8, 3, 'rrrr')
put(g, 8, 4, 'rttr_b')
put(g, 8, 5, 'rrrr')
put(g, 1, 6, 'P___________12')
put(g, 2, 7, 'p_______p')
put(g, 1, 8, '745__8______5')
put(g, 0, 9, 'iiiiiiiDiiiiiii')
add('willa', ['ambient room', 'name "Dom nad jeziorem"', 'music noc', 'night 120', 'interior 1.7', 'bg wood'], g, [
    'nocleg',
    'obj radio_w 2 1 radio down s_dom_radio',
    'obj gramofon_w 12 7 gramophone left s_dom_gramofon',
    'obj sejf_w 13 1 safe down s_dom_sejf',
    'warp 7 9 @willa',
])


# ------------------------------------------------------------------ lokale (wnętrza sklepów, barów, restauracji)
# każdy rodzaj lokalu ma własne wnętrze; wyjście 'warp X Y @powrot' wraca przed witrynę, którą gracz wszedł
def shop(mid, name, music, rows, ents, ceil='1.5', amb='room', look=()):
    g = [list(r) for r in rows]
    add(mid, ['ambient ' + amb, 'name "%s"' % name, 'music ' + music, 'night 120', 'interior ' + ceil, 'bg wood'] + list(look), g, ents)

shop('s_apteka', 'Apteka Rexall', 'noc', [
    'QQQQQQQQQQQ',
    'QSSSSuSSSSQ',
    'Q_________Q',
    'Q__KKKKK__Q',
    'QqqqqqqqqqQ',
    'Qe_qqqqq_eQ',
    'Qp_______pQ',
    'QQQQQDQQQQQ'], [
    'npc aptekarz_s 5 2 feliks down s_sklep_apteka',
    'obj tel_apteka 8 2 phone down -',
    'warp 5 7 @powrot 0 0',
], look=('ceiling plaster', 'lamps globe', 'tint 0.95 1.0 1.15'))
shop('s_piekarnia', 'Piekarnia', 'polonia', [
    'RRRRRRRRRRR',
    'RSSSf_fSSSR',
    'R_________R',
    'R__KKKKK__R',
    'R_________R',
    'R_t_____t_R',
    'Rp_______pR',
    'RRRRRDRRRRR'], [
    'npc piekarka_s 5 2 piekarz down s_sklep_piekarnia',
    'npc klientka_p 3 4 helena up -',
    'warp 5 7 @powrot 0 0',
], look=('ceiling beams', 'lamps globe', 'tint 1.2 0.95 0.7'))
shop('s_delikatesy', 'Delikatesy i sklep spożywczy', 'italia', [
    'iiiiiiiiiiii',
    'iSSSSSSSSSSi',
    'i__________i',
    'iX__KKKK__ki',
    'i__________i',
    'iS_S____S_Si',
    'iS_S____S_Si',
    'ik________Xi',
    'iiiiiDiiiiii'], [
    'npc sprzedawca_s 6 2 pan down s_sklep_delikatesy',
    'warp 5 8 @powrot 0 0',
], look=('ceiling tin', 'lamps ceillamp', 'tint 1.05 1.0 0.9'))
shop('s_pub', 'Pub pod Koniczyną', 'bar', [
    'WWWWWWWWWWWWWW',
    'WSSSSSSSSSSSSW',
    'W____________W',
    'W_bbbbbbbb___W',
    'W____________W',
    'W_t___t___t__W',
    'W____________W',
    'WP__t___t___pW',
    'Wkk__________W',
    'WWWWWWDWWWWWWW'], [
    'npc barman_s 5 2 barman down s_sklep_pub',
    'npc pijak_pub 11 4 menel left -',
    'npc bywalec_pub 2 6 robotnik right -',
    'obj gramofon_pub 12 2 gramophone down s_dom_gramofon',
    'warp 6 9 @powrot 0 0',
], amb='crowd', look=('ceiling dark', 'lamps chandelier', 'tint 0.9 0.65 0.4'))
shop('s_restauracja', 'Restauracja hotelu Lexington', 'bar', [
    'jjjjjjjjjjjjjjjj',
    'jP___u____u___pj',
    'j______________j',
    'j_t___t___t___tj',
    'j______________j',
    'j_t___t___t___tj',
    'j______________j',
    'jp____bb______pj',
    'j______________j',
    'jjjjjjjDjjjjjjjj'], [
    'npc maitre_s 8 7 kelner down s_sklep_restauracja',
    'npc gosc_r1 4 4 flapper right -',
    'npc gosc_r2 12 2 pan left -',
    'obj gramofon_r 14 8 gramophone left s_dom_gramofon',
    'warp 7 9 @powrot 0 0',
], ceil='1.8', amb='crowd', look=('ceiling tin', 'lamps chandelier', 'tint 1.15 1.0 0.8'))
shop('s_chopsuey', 'Bar Chop Suey', 'chiny', [
    'jjjjjjjjjjjj',
    'jSSS_ff_SSSj',
    'j__________j',
    'j__KKKKKK__j',
    'j__________j',
    'j_t__t__t__j',
    'j__________j',
    'jp_t__t__t_j',
    'j__________j',
    'jjjjjDjjjjjj'], [
    'npc kucharz_s 5 2 kelner down s_sklep_chopsuey',
    'npc gosc_c1 1 6 robotnik right -',
    'warp 5 9 @powrot 0 0',
], look=('ceiling plaster', 'lamps lantern', 'tint 1.0 0.8 0.75'))
shop('s_herbaciarnia', 'Herbaciarnia Złoty Smok', 'chiny', [
    'zzzzzzzzzzz',
    'zSSpu_upSSz',
    'z_________z',
    'z__KKKKK__z',
    'z_________z',
    'zt___t___tz',
    'zp_______pz',
    'zzzzzDzzzzz'], [
    'npc herbaciarka_s 5 2 helena down s_sklep_herbaciarnia',
    'warp 5 7 @powrot 0 0',
], look=('ceiling dark', 'lamps lantern', 'tint 1.1 1.0 0.6'))
shop('s_lombard', 'Lombard i rusznikarnia', 'noc', [
    'RRRRRRRRRRR',
    'RSSuS_SuSSR',
    'R_________R',
    'RIIKKKKKIIR',
    'Ro_ooooo_oR',
    'RX_kooooXkR',
    'Ro_ooooo_oR',
    'RRRRRDRRRRR'], [
    'npc lombardzista_s 5 2 mickey down s_sklep_lombard',
    'obj sejf_lomb 1 2 safe right -',
    'warp 5 7 @powrot 0 0',
], look=('ceiling plaster', 'lamps ceillamp', 'tint 0.85 1.0 0.8'))
shop('s_trafika', 'Trafika', 'noc', [
    'iiiiiiiii',
    'iSSSuSSSi',
    'i_______i',
    'i_KKKKK_i',
    'i_______i',
    'ip_____pi',
    'iiiiDiiii'], [
    'npc trafikant_s 4 2 robotnik down s_sklep_trafika',
    'obj radio_traf 7 2 radio down -',
    'warp 4 6 @powrot 0 0',
], look=('ceiling tin', 'lamps globe', 'tint 1.15 0.95 0.75'))

shop('s_stacja', 'Stacja benzynowa', 'noc', [
    'RRRRRRRRR',
    'RSSSuSSkR',
    'R_______R',
    'R_KKKK__R',
    'R_______R',
    'Re__t__XR',
    'Rk_____kR',
    'RRRRDRRRR'], [
    'npc stacyjny_s 4 2 robotnik down s_sklep_stacja',
    'npc szofer_st 5 5 bronek left - sit',
    'obj radio_st 7 2 radio down -',
    'warp 4 7 @powrot 0 0',
], look=('ceiling tin', 'lamps ceillamp', 'tint 1.1 1.0 0.85'))

shop('salon_aut', 'Salon Harding Motors', 'bar', [
    'QQQQQQQQQQQQQQQQQQQ',
    'Qpqqqqqqqqqqqqqqqpq',
    'Qqqqqqqqqqqqqqqqqqq',
    'Qqqqqqqrrrrrqqqqqqq',
    'Qqqqqqrrrrrrrqqqqqq',
    'Qqqqqqrrrrrrrqqqqqq',
    'Qqqqqqrrrrrrrqqqqqq',
    'Qqqqqqqrrrrrqqqqqqq',
    'Qqqqqqqqqqqqqqqqqqq',
    'Qeqqqqqqqqqqqqqdqqq',
    'Qeqqqqqqqqqqqqqqquq',
    'Qpqqqqqqqqqqqqqqqpq',
    'QQQQQQQQQDQQQQQQQQQ'], [
    'npc sprzedawca_aut 14 10 lucky left s_salon',
    'obj tel_salon 3 10 phone down -',
    'warp 9 12 @salon',
], ceil='2.3', look=('ceiling tin', 'lamps chandelier', 'tint 1.1 1.05 0.95'))
shop('warsztat', 'Warsztat u Ottona', 'doki', [
    'RRRRRRRRRRRRRRR',
    'RSSSooooooXXXkR',
    'RooooooooooooXR',
    'RmooooooooooooR',
    'RooooooooooooSR',
    'RooooooooooooSR',
    'RooooooooooooSR',
    'RkoooooooooooSR',
    'RkkoooooooooooR',
    'RXooooooooooodR',
    'RRRRRRRDRRRRRRR'], [
    'npc mechanik 11 8 robotnik left s_warsztat',
    'obj radio_warsztat 13 2 radio down s_dom_gramofon',
    'warp 7 10 @garaz',
], ceil='2.1', look=('ceiling beams', 'lamps ceillamp', 'tint 1.05 0.95 0.8'))
shop('szpital', 'Szpital św. Łukasza', 'noc', [
    'QQQQQQQQQQQQQQQ',
    'QqBqqBqqBqqSSSQ',
    'QqqqqqqqqqqqqqQ',
    'QqqqqqqqqqqqqqQ',
    'QqqqqqqqqqKKKqQ',
    'QqBqqBqqqqqqqqQ',
    'QqqqqqqqqqqqqqQ',
    'QeqqeqqqqqqeqpQ',
    'QqqqqqqqqqqqqqQ',
    'QQQQQQQDQQQQQQQ'], [
    'npc lekarz 11 3 feliks down s_szpital',
    'npc pacjent_1 4 6 menel right -',
    'npc siostra_1 7 3 pani left -',
    'obj tel_szpital 13 5 phone down -',
    'warp 7 9 @szpital',
], look=('ceiling plaster', 'lamps globe', 'tint 0.9 1.0 1.1'))
shop('komenda', 'Komenda Policji', 'noc', [
    '###############',
    '#IuuIooI#g#g#g#',
    '#ooooooo#BoBoB#',
    '#odoodoo#ooooo#',
    '#oooooooooooo##',
    '#oooooooooooo##',
    '#oKKKKKKooooeo#',
    '#ooooooooooooo#',
    '#eoeooooopooIo#',
    '#######D#######'], [
    'npc sierzant 5 5 doyle down s_komenda',
    'npc glina_k1 2 4 gliniarz right -',
    'npc zatrzymany_1 10 3 menel down -',
    'obj tel_komenda 8 7 phone down -',
    'warp 7 9 @policja',
], look=('ceiling plaster', 'lamps ceillamp', 'tint 0.95 1.0 0.95'))

# areszt: cela gracza w środku (kafle krat, pryczy i umywalek podmienia wyrok.c)
shop('cela', 'Więzienie stanowe', 'noc', [
    'QQgQQQgQQQgQQ',
    'QBt1QBt1QBt1Q',
    'QoooQoooQoooQ',
    'QoooQoooQoooQ',
    'QIFIQIFIQIFIQ',
    'QoooooooooooQ',
    'QoooooooooooD',
    'QIFIQIFIQIFIQ',
    'QoooQoooQoooQ',
    'QoooQoooQoooQ',
    'QBt1QBt1QBt1Q',
    'QQgQQQgQQQgQQ'], [
    'npc wiezien_a 2 2 menel down -',
    'npc wiezien_b 10 3 robotnik down -',
    'npc wiezien_c 2 8 zbir down -',
    'npc wiezien_d 6 8 robotnik2 up -',
    'npc wiezien_e 10 9 marynarz up -',
    'npc straznik_w 9 5 gliniarz left -',
], ceil='1.6', look=('ceiling plaster', 'lamps ceillamp', 'tint 0.9 0.95 1.0'))

# ------------------------------------------------------------------ miasto (tools/miasto.py)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import miasto as M
CITY = M.build({mm[0]: mm[2] for mm in maps if mm[0] in ('polonia', 'italia', 'chinatown', 'doki')})
city = CITY.g
PARTS = CITY.parts
DR = CITY.doors
BROWAR_DOOR = DR['browar']
PROPERTY_ENTS = [
    'warp %d %d pracownia 5 7 up if KLUCZ_PRACOWNI' % DR['pracownia'],
    'obj drzwi_p %d %d note down s_drzwi_pracowni ifnot KLUCZ_PRACOWNI' % (DR['pracownia'][0], DR['pracownia'][1] + 1),
    'warp %d %d dworzec 13 13 up' % DR['dworzec'],
    'warp %d %d huta 17 18 up if M_HUTA_WEJ' % DR['huta'],
    'warp %d %d gabinet 2 9 up if M_RATUSZ_WEJ' % DR['ratusz'],
    'npc santo_p 299 34 santo right - if _SC_WALSH',
    'npc walsh_p 301 34 walsh left - if _SC_WALSH',
    'npc lucia_f 291 135 lucia up - if _SC_FONTANNA',
    'npc kane_r 214 131 kane down - if _SC_KANE_RATUSZ',
    'npc kane_o 215 131 ochroniarz down - if _SC_KANE_RATUSZ',
    'npc sedzia 282 206 sedzia right - if _SC_SEDZIA',
    'npc fabrizio_c 47 33 fabrizio down - if _SC_CHATA',
    'npc nico_c 52 35 nico left - if _SC_CHATA_NICO',
    'npc bronek_c 78 164 bronek down - if _SC_BRONEK_ZEW',
    'npc kane_l 340 91 kane left - if _SC_LATARNIA',
    'npc lucia_l 338 93 lucia right - if _SC_LAT_LUCIA',
    'npc kessler_l 330 92 kessler right - if _SC_LAT_KESSLER',
    'npc wyscig 264 172 lucky up s_wyscig_start if WYSCIG_OTWARTY',
    'npc percy 264 172 lucky up - if _S_K_WYSCIG ifnot WYSCIG_OTWARTY',
    'npc lucia_w 266 172 lucia up - if _S_K_WYSCIG',
    'npc walsh_b 166 120 walsh up - if _S_K_WALSH ifnot _WALSH_JEDZIE',
    'npc lucia_r2 213 131 lucia left - if _S_K_RATUSZ',
    'npc rosa_n 143 118 pani left - if _S_K_PAOLO',
    'warp %d %d salon_aut 9 11 up' % DR['salon'],
    'warp %d %d warsztat 7 9 up' % DR['garaz'],
    'warp %d %d szpital 7 8 up' % DR['szpital'],
    'warp %d %d komenda 7 8 up' % DR['policja'],
    'warp %d %d mieszkanie 4 5 up if DOM_HALSTED' % DR['halsted'],
    'npc posrednik_h %d %d agent left s_dom_halsted ifnot DOM_HALSTED' % (DR['halsted'][0] + 1, DR['halsted'][1] + 1),
    'warp %d %d apartament 6 7 up if DOM_LOOP' % DR['loop'],
    'npc posrednik_l %d %d agent up s_dom_loop ifnot DOM_LOOP' % (DR['loop'][0] + 1, DR['loop'][1] + 1),
    'warp %d %d willa 7 8 up if DOM_WILLA' % DR['willa'],
    'npc posrednik_w %d %d agent left s_dom_willa ifnot DOM_WILLA' % (DR['willa'][0] - 1, DR['willa'][1] - 1),
]

# --- przeniesienie encji wklejonych dzielnic
def tr(mapname, x, y):
    if mapname in PARTS:
        ox, oy = PARTS[mapname][0], PARTS[mapname][1]
        return 'miasto', x + ox, y + oy
    return mapname, x, y

city_ents = []
for name in PARTS:
    m = [mm for mm in maps if mm[0] == name][0]
    ox, oy = PARTS[name][0], PARTS[name][1]
    for e in m[3]:
        t = e.split()
        if t[0] == 'warp':
            tgt = t[3]
            if tgt in PARTS:
                continue  # przejścia między ulicami nie są już potrzebne
            t[1] = str(int(t[1]) + ox); t[2] = str(int(t[2]) + oy)
            if tgt == 'browar':
                pass
        elif t[0] == 'npc' or t[0] == 'obj':
            t[2] = str(int(t[2]) + ox); t[3] = str(int(t[3]) + oy)
        elif t[0] in ('mob', 'event'):
            t[1] = str(int(t[1]) + ox); t[2] = str(int(t[2]) + oy)
        city_ents.append(' '.join(t))
city_ents.append('warp %d %d browar 13 14 up' % BROWAR_DOOR)
city_ents.extend(PROPERTY_ENTS)

# --- wyjścia z wnętrz prowadzą do miasta
newmaps = []
for (mid, props, rows, ents) in maps:
    if mid in PARTS:
        continue
    ne = []
    for e in ents:
        t = e.split()
        if t[0] == 'warp' and t[3][0] == '@' and t[3][1:] in DR: # kupiony dom: wyjście na wolny kafel przed drzwiami
            dx, dy = DR[t[3][1:]]
            ox, oy, face = [q for q in ((0, 1, 'down'), (-1, 0, 'left'), (1, 0, 'right'), (0, -1, 'up')) if city[dy + q[1]][dx + q[0]] not in SOLID][0]
            ne.append('%s %s %s miasto %d %d %s' % (t[0], t[1], t[2], dx + ox, dy + oy, face))
            continue
        if t[0] == 'warp' and t[3] in PARTS:
            nm, nx, ny = tr(t[3], int(t[4]), int(t[5]))
            t[3] = nm; t[4] = str(nx); t[5] = str(ny)
        if t[0] == 'warp' and mid == 'browar' and t[3] == 'miasto':
            t[4] = str(BROWAR_DOOR[0]); t[5] = str(BROWAR_DOOR[1] + 2)
        ne.append(' '.join(t))
    newmaps.append((mid, props, rows, ne))
maps[:] = newmaps
props = ['name "Chicago"', 'music italia', 'night 120', 'rain 1', 'floors 3', 'ambient street']
for (rid, x, y, w, h, name, music, district, amb, rain, entry) in CITY.regions:
    ex, ey, ed = entry if entry else (w // 2, h // 2, 'down')
    props.append('region %s %d %d %d %d "%s" %s %d %s %d %d %s' % (rid, x, y, w, h, name, music, district, amb, x + ex, y + ey, ed))
props += M.emit(CITY)
maps.insert(1, ('miasto', props, [''.join(r) for r in city], city_ents))

# ------------------------------------------------------------------ zapis
with open(OUT, 'w') as f:
    f.write('# Mapy 3D — wygenerowane przez tools/maps.py, legenda kafli w src/world3d.c\n\n')
    for mid, props, rows, ents in maps:
        f.write('@map %s\n' % mid)
        for p in props:
            f.write(p + '\n')
        f.write('tiles\n')
        for r in rows:
            f.write(r + '\n')
        f.write('endtiles\n')
        for e in ents:
            f.write(e + '\n')
        f.write('\n')
print('map:', len(maps))
