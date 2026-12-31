# Ważne miejsca, ustawione ręcznie. Skrypty fabuły odwołują się do nich po nazwie (id), nie po współrzędnych.
# (id, nazwa, styl, x, z, szer. frontu, głębokość, piętra, szyld, dodatki)
#   front: N E S W albo None = ku najbliższej ulicy; cof = odległość od chodnika; park = szerokość parkingu obok (L/P: po której stronie)
def M(id, nazwa, styl, x, z, w, d, pietra, szyld=None, front=None, cof=0.0, park=0, strona='P', kl=None, wej=1):
    return dict(id=id, nazwa=nazwa, styl=styl, x=x, z=z, w=w, d=d, fl=pietra, szyld=szyld, front=front, cof=cof, park=park, strona=strona, kl=kl, wej=wej)


MIEJSCA = [
    # --- Loop
    M('ratusz', 'Ratusz', 'CIVIC', 1925, 1262, 48, 42, 10, 'cityhall', 'W'),
    M('gielda', 'Giełda Zbożowa', 'SKY', 1895, 1526, 30, 26, 34, 'exchange', 'N'),
    M('opera', 'Opera Miejska', 'THEATRE', 1771, 1328, 48, 27, 10, 'opera', 'W'),
    M('dworzec', 'Dworzec Union', 'DEPOT', 1630, 1330, 50, 42, 4, 'union', 'E', park=0),
    M('teatr', 'Teatr Rialto', 'THEATRE', 2038, 1249, 22, 20, 6, 'rialto', 'W'),
    M('dom_towarowy', 'Dom towarowy Marlowe', 'OFFICE', 2050, 1328, 50, 40, 9, 'department', 'W'),
    M('hotel_grand', 'Hotel Grand', 'HOTEL', 2050, 1392, 48, 40, 16, 'grand', 'W'),
    M('biblioteka', 'Biblioteka Publiczna', 'CIVIC', 2110, 1198, 44, 36, 4, 'library', 'E'),
    M('sad', 'Sąd i Poczta Główna', 'CIVIC', 1987, 1458, 44, 44, 5, 'court', 'N'),
    M('sztuka', 'Instytut Sztuki', 'CIVIC', 2168, 1425, 60, 26, 2, 'museum', 'W', cof=6),
    M('muzeum', 'Muzeum Historii Naturalnej', 'CIVIC', 2182, 1664, 56, 34, 3, 'museum', 'S', cof=8),
    M('bank_loop', 'First Lake Trust', 'BANK', 1868, 1262, 30, 24, 9, 'bank', 'E'),
    M('policja', 'Komenda Główna Policji', 'POLICE', 2041, 1668, 34, 26, 8, 'police', 'W', park=16),
    M('stek', "Steakhouse Delaney's", 'COMMERCIAL', 2006, 1197, 14, 20, 3, 'steakhouse', 'E', kl=3),
    M('odziez_loop', 'Marlowe — moda męska', 'COMMERCIAL', 2006, 1262, 13, 20, 4, 'menswear', 'E', kl=3),
    M('kapelusze', 'Kapelusze Bergmana', 'COMMERCIAL', 2006, 1330, 11, 18, 4, 'hats', 'E', kl=2),
    # --- na północ od rzeki
    M('herald', 'Wieża Herald', 'SKY', 2116, 1036, 28, 28, 30, 'herald', 'E'),
    M('wieza_biala', 'Wieża Biała', 'SKY', 2168, 1036, 26, 28, 24, None, 'W'),
    M('katedra', 'Katedra Najświętszego Imienia', 'CHURCH', 2048, 928, 22, 40, 3, None, 'W', cof=2),
    M('hotel_lakeside', 'Hotel Lakeside', 'HOTEL', 2160, 709, 52, 36, 13, 'lakeside', 'S', cof=1, park=18),
    M('apartament', 'Apartamenty Astor', 'SKY', 2126, 650, 22, 22, 16, None, 'W'),
    M('odziez_gold', 'Salon mody Beaumont', 'COMMERCIAL', 2126, 930, 13, 18, 3, 'gowns', 'E', kl=4),
    M('kawiarnia', 'Café Rivoli', 'COMMERCIAL', 2126, 880, 11, 16, 3, 'cafe', 'E', kl=3),
    M('policja_polnoc', 'Komisariat Lincoln Park', 'POLICE', 1950, 546, 16, 16, 2, 'police', 'S', park=12),
    M('zoo', 'Palmiarnia', 'GLASSHOUSE', 2140, 400, 34, 18, 1, None, 'W', cof=6, park=0),
    M('magazyn_rzeka', 'Magazyny przy Kinzie', 'WAREHOUSE', 1850, 1052, 30, 14, 5, None, 'N'),
    M('przystan_polnoc', 'Hangar łodzi', 'BOATHOUSE', 2176, 404, 16, 12, 1, None, 'E', cof=4),
    # --- Mała Italia i Near West Side
    M('trattoria', 'Trattoria Bella Napoli', 'COMMERCIAL', 1462, 1378, 13, 16, 3, 'trattoria', 'S', park=15, strona='L', kl=1),
    M('dom_matki', 'Kamienica przy Polk Street', 'TENEMENT', 1402, 1334, 9, 16, 4, None, 'S'),
    M('kosciol', 'Kościół Matki Boskiej z Pompei', 'CHURCH', 1452, 1414, 17, 30, 3, None, 'W', cof=2),
    M('piekarnia', 'Piekarnia Esposito', 'COMMERCIAL', 1506, 1401, 9, 14, 3, 'bakery', 'N', kl=0),
    M('krawiec', 'Krawiec Ferrante', 'COMMERCIAL', 1400, 1401, 9, 14, 3, 'tailor', 'N', kl=1),
    M('fryzjer', 'Zakład fryzjerski Sala', 'COMMERCIAL', 1388, 1378, 8, 14, 3, 'barber', 'S', kl=0),
    M('klub_sw_rocha', 'Klub towarzyski Świętego Rocha', 'COMMERCIAL', 1520, 1378, 9, 15, 3, None, 'S', kl=0),
    M('szpital', 'Szpital Hrabstwa Cook', 'HOSPITAL', 1340, 1440, 72, 34, 7, 'hospital', 'E', cof=2, park=0),
    M('policja_zachod', 'Komisariat Maxwell Street', 'POLICE', 1478, 1518, 16, 16, 3, 'police', 'S', park=12),
    M('stadion', 'Hala bokserska Madison', 'STADIUM', 1220, 1262, 44, 40, 3, None, 'S', cof=1),
    M('warsztat_gino', "Warsztat Gina", 'WARSZTAT', 1530, 1716.5, 13, 17, 2, None, 'E', cof=0.4),  # między Archer a nasypem; obok podwórko (PLAC_WPROST)
    M('lombard', 'Lombard na Maxwell', 'COMMERCIAL', 1448, 1541, 9, 13, 2, 'pawn', 'N', kl=0),
    M('czynszowka', 'Pokoje na wynajem przy Halsted', 'TENEMENT', 1530, 1476, 12, 14, 4, 'rooms', 'E', kl=0),
    # --- Polonia
    M('kosciol_polonia', 'Kościół Świętego Stanisława', 'CHURCH', 1402, 1024, 22, 40, 3, None, 'W', cof=3),
    M('policja_polonia', 'Komisariat Division Street', 'POLICE', 1400, 968, 16, 16, 2, 'police', 'S', park=12),
    M('pierogarnia', 'Restauracja Pod Orłem', 'COMMERCIAL', 1338, 991, 12, 15, 2, 'pierogi', 'N', park=14, kl=1),
    M('kino_polonia', 'Kino Crown', 'THEATRE', 1270, 970, 18, 22, 3, 'cinema', 'S'),
    M('dom_polonia', 'Dwurodzinny dom przy Cortez', 'TWOFLAT', 1340, 1050, 7, 13, 2, None, 'S', cof=1.6),
    M('ogrod', 'Dom Kultury Polskiej', 'CIVIC', 1220, 966, 20, 18, 2, None, 'S', cof=1),
    # --- West Side
    M('bungalow', 'Bungalow przy Division', 'BUNGALOW', 800, 992, 7, 13, 1, None, 'N', cof=3.4),
    M('kino_zachod', 'Kino Paradise', 'THEATRE', 860, 1280, 20, 24, 4, 'cinema', 'S', park=16),
    M('jadlodajnia', 'Jadłodajnia Dixie', 'DINER', 800, 1309, 15, 7, 1, 'diner', 'N', cof=5, park=14, kl=1),
    M('szkola', 'Szkoła Garfield', 'SCHOOL', 927, 1345, 34, 18, 3, 'school', 'W', cof=3),
    M('kosciol_zachod', 'Kościół metodystów', 'CHURCH', 727, 1012, 14, 26, 2, None, 'W', cof=3),
    M('uzywane', 'Auta używane u Mickeya', 'GARAGE', 1000, 1284, 16, 13, 1, 'usedcars', 'S', cof=0, park=20),
    # --- południe
    M('hotel_lexington', 'Hotel Lexington', 'HOTEL', 2160, 1768, 38, 24, 10, 'lexington', 'W', park=16, strona='L'),
    M('salon_aut', 'Salon samochodowy Lakeshore', 'SHOWROOM', 2106, 1836, 26, 20, 2, 'autosalon', 'E', park=18),
    M('klub_asy', 'Klub Cztery Asy', 'COMMERCIAL', 2004, 1776, 13, 18, 4, 'pub', 'E', kl=1),
    M('klub_jazz', 'Klub Midnight Garden', 'COMMERCIAL', 2006, 2080, 16, 20, 2, 'dance', 'E', park=16, kl=1),
    M('chinska', 'Restauracja Złoty Smok', 'COMMERCIAL', 1866, 1842, 12, 16, 3, 'chopsuey', 'E', park=12, kl=1),
    M('herbaciarnia', 'Herbaciarnia Wonga', 'COMMERCIAL', 1893, 1830, 9, 14, 3, 'tea', 'W', kl=1),
    M('szpital_mercy', 'Szpital Miłosierdzia', 'HOSPITAL', 2156, 1904, 44, 30, 5, 'hospital', 'E', cof=2),
    M('boisko', 'Stadion baseballowy White Stockings', 'STADIUM', 1812, 1988, 114, 76, 3, None, 'N', cof=2),
    M('policja_poludnie', 'Komisariat 47. Ulicy', 'POLICE', 1980, 2118, 16, 16, 2, 'police', 'S', park=12),
    M('willa_kenwood', 'Rezydencja przy Prairie Avenue', 'MANSION', 2202, 1990, 15, 14, 3, None, 'W', cof=5),
    M('odziez_poludnie', 'Odzież Kowalski i Syn', 'COMMERCIAL', 2006, 2160, 11, 16, 2, 'menswear', 'E', kl=1),
    M('uni_1', 'Uniwersytet — aula', 'SCHOOL', 2070, 2272, 56, 18, 4, 'school', 'N', cof=4),
    M('uni_2', 'Uniwersytet — biblioteka', 'SCHOOL', 2112, 2318, 44, 16, 4, None, 'E', cof=5),
    M('uni_3', 'Uniwersytet — laboratoria', 'SCHOOL', 2040, 2318, 44, 16, 4, None, 'W', cof=5),
    M('uni_4', 'Uniwersytet — kaplica', 'CHURCH', 2076, 2352, 18, 34, 3, None, 'S', cof=4),
    M('drewniak', 'Drewniany domek przy Hoyne', 'COTTAGE', 1160, 2196, 6, 11, 1, None, 'E', cof=1.6),
    M('browar', 'Browar Schwarzmanna', 'FACTORY', 1580, 1730, 40, 26, 4, 'brewery', 'W', cof=1),
    M('rzeznia', 'Zakłady mięsne Kessler', 'WAREHOUSE', 1220, 1862, 60, 30, 5, None, 'S', cof=2),
    M('dom_beverly', 'Dom na wzgórzu Beverly', 'HOUSE', 1230, 2590, 10, 11, 2, None, 'N', cof=6),
    M('szkola_poludnie', 'Szkoła Englewood', 'SCHOOL', 1713, 2283, 36, 18, 3, 'school', 'E', cof=4),
    M('kosciol_poludnie', 'Kościół baptystów Olivet', 'CHURCH', 1976, 2030, 16, 30, 2, None, 'W', cof=2),
    M('zlomowisko', 'Złomowisko Riordana', 'SHED', 1590, 2300, 20, 14, 1, None, 'W', cof=6),
    M('port', 'Magazyny portowe', 'WAREHOUSE', 2312, 2446, 30, 20, 3, None, 'S', cof=2),
    # --- North Shore
    M('willa_a', 'Willa Belmonte', 'VILLA', 2210, 120, 20, 14, 3, None, None, cof=10),
    M('willa_b', 'Dwór Ravenswood', 'VILLA', 1836, 80, 22, 15, 3, None, None, cof=14),
    M('klub_golf', 'Klub golfowy Skokie', 'VILLA', 1372, 214, 26, 14, 2, None, None, cof=9, park=22),
    # --- Riverside
    M('kosciol_wies', 'Kościół w Riverside', 'CHAPEL', 340, 1190, 9, 17, 1, None, None, cof=5),
    M('szeryf', 'Biuro szeryfa', 'POLICE', 262, 1106, 10, 10, 1, 'police', None, cof=1, park=10),
    M('gospoda', 'Gospoda Riverside', 'COMMERCIAL', 302, 1216, 12, 13, 2, 'saloon', None, cof=0.5, park=14, kl=2),
    M('mlyn', 'Młyn', 'ELEVATOR', 236, 1010, 14, 14, 4, 'feed', None, cof=4),
    M('stacja_wies', 'Stacja Riverside', 'DEPOT', 500, 1116, 18, 8, 1, 'depot', None, cof=2, park=16),
    M('farma_rzeka', 'Gospodarstwo nad rzeką', 'FARMHOUSE', 1108, 462, 10, 8, 2, None, None, cof=6),
    M('stodola_rzeka', 'Stodoła nad rzeką', 'BARN', 1130, 478, 14, 10, 1, None, None, cof=9),
    # --- wzgórza i okolice
    M('zajazd', 'Zajazd Pod Wilkiem', 'CABIN', 800, 380, 18, 12, 2, 'roadhouse', None, cof=6, park=20, kl=2),
    M('mysliwska', 'Domek myśliwski', 'CABIN', 566, 164, 16, 11, 2, None, None, cof=8),
    M('domek_jezioro', 'Domek nad jeziorem', 'CABIN', 700, 430, 9, 8, 1, None, None, cof=6),
    M('tartak', 'Tartak', 'SHED', 566, 500, 24, 12, 1, 'lumber', None, cof=7),
    M('kamieniolom', 'Kamieniołom', 'SHED', 236, 294, 16, 9, 1, None, None, cof=4),
    # --- lotnisko, tor
    M('lotnisko', 'Terminal lotniska', 'DEPOT', 716, 2230, 34, 14, 2, 'depot', 'W', cof=6, park=26),
    M('hangar_1', 'Hangar 1', 'SHED', 740, 1974, 30, 22, 1, None, 'N', cof=9, wej=0),
    M('hangar_2', 'Hangar 2', 'SHED', 790, 1950, 30, 22, 1, None, 'N', cof=9, wej=0),
]

# miejsca bez ulicy przed frontem (mola), ustawione dokładnie: (opis, x, z, szer. frontu, głębokość)
def W(id, nazwa, styl, x, z, w, d, pietra, szyld=None, front='N', kl=None):
    return dict(id=id, nazwa=nazwa, styl=styl, fl=pietra, szyld=szyld, front=front, kl=kl), x, z, w, d, None


WPROST = [
    W('terminal', 'Terminal pasażerski Navy Pier', 'DEPOT', 2272, 1034, 21, 15, 3, 'pier', 'W'),
    W('hala_przyjazd', 'Hala przyjazdów Navy Pier', 'CIVIC', 2302, 1034.5, 40, 12, 2, None, 'N'),
    W('hala_molo', 'Hala towarowa Navy Pier', 'WAREHOUSE', 2341, 1034.5, 32, 12, 2, None, 'N'),
    W('oranzeria', 'Oranżeria w Garfield Park', 'GLASSHOUSE', 1047, 1402, 24, 13, 1, None, 'W'),
    W('kaplica_cmentarz', 'Kaplica cmentarna', 'CHAPEL', 1071, 482, 8, 13, 1, None, 'W'),
    W('laznia_plaza', 'Pawilon plażowy', 'PAVILION', 2212.5, 512, 18, 8, 1, None, 'E'),
    W('przystan_humboldt', 'Przystań wioślarska', 'BOATHOUSE', 1086, 700, 11, 8, 1, None, 'E'),
    W('sala_molo', 'Sala balowa Navy Pier', 'RESORT', 2424, 1034, 20, 18, 1, 'dance', 'W', kl=3),
    W('restauracja_molo', 'Restauracja „Oyster House” na molo', 'RESORT', 2351, 1063.5, 20, 12, 1, 'oyster', 'N', kl=3),
]
# działki ustawione ręcznie (src/molo.c): (rodzaj, x, z, szerokość wzdłuż frontu, głębokość, front, odmiana, kafel podłoża albo None = bez zmian)
PLAC_WPROST = [
    ('MPLAC', 2251.75, 1036.35, 24.9, 52.5, 'S', 0, '='), ('LODZIE', 2252, 1069, 14, 12, 'S', 0, None),
    ('MPASAZ', 2302, 1023, 40, 10, 'N', 0, '='), ('MPASAZ', 2273, 1020.6, 17, 5.2, 'N', 1, '='), ('MPASAZ', 2273, 1047.4, 17, 5.2, 'S', 1, '='),
    ('TARG', 2302, 1045.6, 42, 8.8, 'S', 0, '='), ('NABRZEZE', 2341, 1023, 32, 10, 'N', 0, '='), ('MPASAZ', 2341, 1045.5, 32, 9, 'S', 1, '='),
    ('TARAS', 2335.6, 1061, 10, 21, 'S', 0, '='), ('TARAS', 2366.4, 1061, 10, 21, 'S', 0, '='), ('TARAS', 2351, 1053.4, 20.6, 6.2, 'N', 1, '='),
    ('LUNAPARK', 2386, 1034, 56, 32, 'S', 0, '='), ('MPASAZ', 2424, 1020.8, 19, 5.6, 'N', 1, '='), ('MPASAZ', 2424, 1047.2, 19, 5.6, 'S', 1, '='), ('CYPEL', 2443, 1034, 18, 32, 'S', 0, '='),
    ('WARSZTAT', 1525, 1731.6, 16, 24, 'E', 0, 'l'),  # podwórko warsztatu wujka
    ('TARG', 1631, 1380, 48, 13, 'E', 1, ':'),  # targ pod gołym niebem za dworcem
]
# promenady: którędy spacerują ludzie poza chodnikami i parkami (połowa szerokości, punkty)
PROMENADY = [
    (1.2, [(2242.5, 1021), (2262, 1021), (2283, 1020.8), (2321, 1021), (2358, 1021.4), (2364, 1025.4), (2380, 1026.2), (2396, 1026.2), (2411, 1025), (2416, 1021), (2434, 1021), (2440, 1026), (2449.5, 1026)]),  # molo: strona statków
    (1.2, [(2242.5, 1048.5), (2262, 1048.4), (2283, 1047.6), (2321, 1046.4), (2358, 1046.6), (2364, 1042.8), (2380, 1041.8), (2396, 1041.8), (2411, 1043), (2416, 1047), (2434, 1047), (2440, 1042), (2449.5, 1042)]),  # molo: strona targu
    (0.9, [(2246, 1021), (2246, 1034), (2246, 1048.5)]), (0.9, [(2364, 1025.4), (2364, 1034), (2364, 1042.8)]), (0.9, [(2411, 1025), (2409.5, 1034), (2411, 1043)]), (0.9, [(2449.5, 1026), (2449.5, 1034), (2449.5, 1042)]),
]
PARKINGI_WPROST = [('p_przystan', 2253, 1003, 22, 13, 'S')]

# stacje benzynowe i warsztaty przy drogach: (id, x, z)
STACJE = [('sta_italia', 1532, 1212), ('sta_polonia', 1210, 992), ('sta_zachod', 815, 754), ('sta_polnoc', 1822, 488), ('sta_levee', 1980, 1724), ('sta_poludnie', 1902, 2366), ('sta_yards', 1296, 2262),
          ('sta_riverside', 420, 1302), ('sta_las', 672, 728), ('sta_lotnisko', 620, 2126), ('sta_north', 1524, 262)]
WARSZTATY = [('war_polnoc', 1764, 890), ('war_zachod', 905, 1150), ('war_poludnie', 2036, 2452), ('war_south', 2142, 2482), ('war_polonia', 1260, 760)]

# samodzielne parkingi: (id, x, z, szer. wzdłuż ulicy, głębokość)
PARKINGI = [('p_boisko', 1850, 2060, 40, 22), ('p_wesole', 1912, 2384, 42, 18), ('p_plaza_n', 2222, 600, 40, 12), ('p_molo', 2150, 994, 20, 16), ('p_dworzec', 1586, 1330, 40, 22), ('p_muzeum', 2160, 1690, 22, 14),
            ('p_loop1', 1812, 1395, 26, 22), ('p_loop2', 1925, 1395, 24, 22), ('p_szpital', 1296, 1425, 26, 18), ('p_stadion', 1220, 1312, 40, 22), ('p_tor', 346, 2110, 60, 14), ('p_plaza_s', 2236, 1990, 40, 14),
            ('p_uni', 2036, 2394, 26, 18), ('p_polonia', 1296, 1012, 24, 20), ('p_motory', 2154, 1840, 22, 16), ('p_riverside', 322, 1140, 22, 14), ('p_italia', 1530, 1420, 20, 18), ('p_gold', 1995, 666, 20, 18),
            ('p_rnorth', 1870, 970, 24, 20), ('p_yards', 1322, 2060, 26, 20), ('p_oldtown', 1806, 610, 20, 18), ('p_wid', 206, 66, 16, 10)]

GOSPODARSTWA = [(146, 1470), (260, 1440), (470, 1500), (450, 1620), (200, 1590), (176, 2110), (330, 2300), (200, 2380), (208, 1668), (440, 1960), (1420, 90), (1060, 180)]
CHATY = [(480, 184), (520, 476), (610, 470), (740, 300), (700, 250), (330, 180), (150, 446), (420, 640), (260, 560), (860, 120), (360, 470), (180, 230)]

# pojedyncze obiekty: (rodzaj DK_*, x, z, yaw°, skala)
OBIEKTY = [
    ('LIGHTHOUSE', 2445, 1034, 0, 1.2), ('FERRIS', 2374, 1034, 90, 1.0), ('CAROUSEL', 2392, 1034, 0, 1.0), ('LIGHTHOUSE', 2318, 1335, 0, 0.7), ('BOAT', 2300, 295, 80, 1.0), ('BOAT', 2320, 311, 260, 1.0), ('BOAT', 2300, 2115, 85, 1.0), ('BOAT', 2326, 2132, 265, 1.0), ('STALL', 2290, 2123, 90, 1.0), 
    ('LOOKOUT', 196, 62, 0, 1.0), ('RADIOMAST', 330, 90, 0, 1.4), ('WHITECITY', 1950, 2426, 0, 1.0),
    ('RACETRACK', 450, 2110, 90, 1.0), ('STOCKGATE', 1296, 2040, 90, 1.0), ('GASHOLDER', 1490, 1650, 0, 1.0), ('GASHOLDER', 1452, 1642, 0, 0.9), ('GASHOLDER', 1700, 850, 0, 1.0),
    ('FREIGHTER', 2380, 2433, 90, 1.0), ('FREIGHTER', 2384, 2493, 90, 1.0), ('CRANE', 2326, 2416, 0, 1.0), ('CRANE', 2326, 2512, 0, 1.0), ('CRANE', 2336, 2580, 0, 1.0),
    ('BOAT', 2262, 1370, 20, 1.0), ('BOAT', 2272, 1396, 200, 1.0), ('BOAT', 2256, 1418, 90, 1.0), ('BOAT', 640, 396, 40, 1.0), ('BOAT', 2338, 316, 10, 1.0),
    ('TERMINAL', 0, 0, 0, 0)]
OBIEKTY = [o for o in OBIEKTY if o[4] > 0]
