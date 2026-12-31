# Dzielnice, parcele i ważne miejsca. Każda dzielnica ma własną mieszankę domów, klasę mieszkańców i nawierzchnie.

# ---------------------------------------------------------------- style budynków (kolejność jak BS_* w engine.h)
STYLE = ['TENEMENT', 'TWOFLAT', 'BUNGALOW', 'COMMERCIAL', 'OFFICE', 'DECO', 'WAREHOUSE', 'FACTORY', 'SHED', 'CIVIC', 'THEATRE', 'CHURCH', 'GAS', 'HOUSE', 'HOTEL', 'DEPOT',
         'SHOWROOM', 'POLICE', 'HOSPITAL', 'GARAGE', 'BANK',
         'ROWHOUSE', 'MANSION', 'VILLA', 'COTTAGE', 'FARMHOUSE', 'BARN', 'CABIN', 'COURT', 'SKY', 'MARKET', 'DINER', 'SCHOOL', 'ELEVATOR', 'STADIUM', 'GLASSHOUSE', 'PAVILION', 'LIGHTHOUSE', 'BOATHOUSE', 'CHAPEL', 'RESORT', 'WARSZTAT']
ST = {n: i for i, n in enumerate(STYLE)}

# ---------------------------------------------------------------- szyldy: nazwa -> tekst (kolejność = numer w atlasie)
SZYLDY = ['bakery', 'deli', 'barber', 'pawn', 'hardware', 'laundry', 'tobacco', 'pharmacy', 'trattoria', 'pub', 'lexington', 'tailor', 'grocery', 'chopsuey', 'tea', 'gino',
          'bank', 'theatre', 'garage', 'hotel', 'diner', 'flowers', 'books', 'jeweler', 'shoes', 'music', 'herald', 'police', 'hospital', 'motors', 'gasoline', 'billiards',
          'steakhouse', 'cafe', 'oyster', 'cafeteria', 'lunch', 'pierogi', 'ristorante', 'hats', 'menswear', 'gowns', 'furs', 'dimestore', 'drugs', 'butcher', 'fish', 'candy',
          'radio', 'furniture', 'photo', 'loans', 'dentist', 'funeral', 'dance', 'bowling', 'cinema', 'rialto', 'grand', 'lakeside', 'rooms', 'icecream', 'bicycles', 'locksmith',
          'gunsmith', 'cigars', 'newsstand', 'paint', 'plumber', 'saloon', 'winebar', 'gym', 'post', 'fire', 'school', 'union', 'depot', 'feed', 'general', 'roadhouse',
          'autoparts', 'autosalon', 'usedcars', 'department', 'opera', 'museum', 'library', 'cityhall', 'court', 'exchange', 'brewery', 'lumber', 'pier', 'casket', 'toys', 'optician']
SG = {n: i for i, n in enumerate(SZYLDY)}

SKLEPY = {  # co się otwiera przy ulicach danej dzielnicy
    'loop': 'menswear gowns hats furs jeweler shoes books cigars cafeteria cafe steakhouse oyster department dimestore drugs optician photo barber flowers bank rialto lunch candy'.split(),
    'gold': 'gowns furs jeweler flowers cafe steakhouse winebar menswear hats books drugs cigars photo bank'.split(),
    'italia': 'bakery deli grocery barber tailor trattoria ristorante flowers cafe butcher fish shoes tobacco funeral pharmacy candy'.split(),
    'polonia': 'pierogi bakery butcher grocery barber shoes saloon tailor funeral pharmacy hardware photo music dance loans'.split(),
    'zachod': 'grocery drugs bakery hardware laundry barber icecream bicycles cinema dentist shoes diner candy radio furniture'.split(),
    'levee': 'pub billiards pawn loans tobacco rooms saloon lunch barber dance cigars gym gunsmith winebar'.split(),
    'chinatown': 'chopsuey tea grocery laundry tea chopsuey fish pharmacy'.split(),
    'poludnie': 'grocery barber laundry music billiards tailor pharmacy lunch dance photo butcher rooms saloon hats radio'.split(),
    'robotnicza': 'saloon grocery butcher hardware pawn lunch barber laundry tobacco billiards bakery rooms'.split(),
    'motory': 'motors autosalon usedcars autoparts motors autoparts lunch'.split(),
    'miasteczko': 'general feed barber bakery drugs hardware icecream post saloon butcher'.split(),
    'magazyny': 'lunch saloon paint plumber casket autoparts'.split(),
}

# typ -> klasa zamieszkania (0 bieda, 1 robotnicza, 2 średnia, 3 zamożna, 4 bogata), sklepy, mieszanka parceli
# parcela: (waga, styl, szer min-max, głęb min-max, piętra min-max, cofnięcie, odstęp min-max)
TYPY = {
    'loop': (3, 'loop', [(5, 'OFFICE', 14, 22, 16, 22, 8, 15, 0, 0, 0), (4, 'SKY', 16, 22, 17, 22, 16, 34, 0, 0, 0), (3, 'DECO', 16, 22, 17, 22, 14, 30, 0, 0, 0), (3, 'COMMERCIAL', 8, 13, 14, 20, 3, 6, 0, 0, 0), (1, 'HOTEL', 13, 18, 16, 20, 9, 16, 0, 0, 0)]),
    'obrzeze': (2, 'loop', [(4, 'COMMERCIAL', 8, 14, 13, 19, 3, 6, 0, 0, 0), (3, 'OFFICE', 12, 18, 14, 20, 5, 10, 0, 0, 0), (2, 'HOTEL', 11, 15, 14, 18, 6, 11, 0, 0, 0), (2, 'WAREHOUSE', 13, 20, 14, 20, 4, 7, 0, 0, 0), (1, 'SKY', 15, 18, 16, 20, 13, 20, 0, 0, 0)]),
    'gold': (4, 'gold', [(5, 'ROWHOUSE', 5, 7.5, 12, 16, 3, 4, 1.4, 0, 0), (4, 'MANSION', 11, 16, 12, 16, 3, 3, 2.5, 1.5, 4), (3, 'SKY', 15, 20, 16, 20, 12, 22, 0.8, 1, 2), (2, 'COURT', 16, 20, 17, 20, 5, 8, 0.8, 0.5, 2), (1, 'HOTEL', 14, 18, 15, 19, 9, 15, 0, 0, 1)]),
    'rivernorth': (1, 'magazyny', [(5, 'WAREHOUSE', 13, 22, 15, 21, 4, 8, 0, 0, 0), (3, 'COMMERCIAL', 8, 12, 13, 18, 2, 4, 0, 0, 0), (2, 'FACTORY', 15, 22, 15, 20, 2, 4, 0, 0, 2), (2, 'OFFICE', 13, 18, 14, 19, 5, 9, 0, 0, 0), (1, 'GARAGE', 12, 15, 13, 17, 1, 2, 0, 0, 1)]),
    'oldtown': (2, 'gold', [(6, 'ROWHOUSE', 5, 7, 11, 15, 2, 3, 1.6, 0, 0), (4, 'TWOFLAT', 5.5, 7, 11, 15, 2, 3, 1.6, 0.6, 1.4), (2, 'COURT', 15, 19, 16, 20, 3, 5, 1.0, 0.5, 2), (2, 'COMMERCIAL', 6, 10, 12, 16, 2, 4, 0, 0, 0), (1, 'HOUSE', 7, 9, 9, 12, 2, 3, 3, 2, 4)]),
    'wille': (4, None, [(1, 'VILLA', 13, 20, 10, 15, 2, 3, 9, 12, 24)]),
    'polonia': (1, 'polonia', [(6, 'TENEMENT', 6, 9, 13, 18, 3, 4, 0.2, 0, 0.3), (4, 'TWOFLAT', 5.5, 7, 11, 15, 2, 3, 1.2, 0.5, 1.2), (2, 'COTTAGE', 5, 6.5, 8, 12, 1, 2, 1.6, 0.8, 1.6), (2, 'COMMERCIAL', 6, 9, 12, 16, 2, 4, 0, 0, 0), (1, 'WAREHOUSE', 11, 16, 13, 17, 2, 4, 0, 0, 1)]),
    'italia': (0, 'italia', [(7, 'TENEMENT', 6, 10, 13, 18, 3, 5, 0, 0, 0.2), (3, 'COMMERCIAL', 6, 9, 12, 16, 3, 4, 0, 0, 0), (2, 'COTTAGE', 5, 6, 8, 12, 1, 2, 1.0, 0.5, 1.4), (1, 'TWOFLAT', 5.5, 7, 11, 14, 2, 3, 0.8, 0.3, 1)]),
    'zachod': (2, 'zachod', [(6, 'BUNGALOW', 5.5, 7, 11, 14, 1, 1, 3.2, 1.6, 2.6), (4, 'TWOFLAT', 5.5, 7, 11, 15, 2, 2, 2.4, 1.0, 2.0), (2, 'COURT', 15, 20, 16, 20, 3, 4, 1.2, 1, 2.4), (1, 'HOUSE', 7, 9, 9, 12, 2, 2, 3.4, 2.4, 4)]),
    'zachodb': (1, 'zachod', [(5, 'TWOFLAT', 5.5, 7, 11, 15, 2, 3, 1.8, 0.8, 1.6), (4, 'COTTAGE', 5, 6.5, 8, 12, 1, 2, 2.2, 1.0, 2.2), (3, 'TENEMENT', 7, 10, 13, 17, 3, 3, 0.8, 0.4, 1.4), (2, 'BUNGALOW', 5.5, 7, 10, 13, 1, 1, 2.8, 1.4, 2.4)]),
    'fabryki': (0, 'magazyny', [(5, 'FACTORY', 16, 30, 16, 24, 2, 4, 1, 2, 6), (4, 'WAREHOUSE', 14, 26, 15, 22, 2, 5, 0.5, 0, 4), (3, 'SHED', 12, 24, 12, 20, 1, 1, 2, 2, 6), (1, 'GARAGE', 12, 16, 12, 16, 1, 2, 1, 1, 3)]),
    'levee': (0, 'levee', [(5, 'COMMERCIAL', 6, 10, 12, 17, 2, 4, 0, 0, 0), (4, 'TENEMENT', 6, 9, 13, 17, 3, 4, 0, 0, 0.3), (2, 'HOTEL', 9, 13, 13, 17, 4, 6, 0, 0, 0), (1, 'WAREHOUSE', 11, 15, 13, 17, 3, 4, 0, 0, 0)]),
    'chinatown': (1, 'chinatown', [(6, 'COMMERCIAL', 5.5, 9, 12, 16, 2, 4, 0, 0, 0), (3, 'TENEMENT', 6, 9, 12, 16, 3, 3, 0, 0, 0.3)]),
    'motory': (2, 'motory', [(5, 'SHOWROOM', 13, 18, 14, 18, 2, 3, 0, 0, 0.5), (3, 'COMMERCIAL', 9, 13, 13, 17, 2, 4, 0, 0, 0), (2, 'GARAGE', 13, 17, 14, 18, 1, 2, 0, 0, 1)]),
    'poludnie': (1, 'poludnie', [(5, 'ROWHOUSE', 5, 6.5, 11, 15, 3, 3, 1.6, 0, 0), (4, 'TWOFLAT', 5.5, 7, 11, 15, 2, 3, 1.8, 0.6, 1.6), (3, 'COURT', 15, 20, 16, 20, 3, 4, 1.0, 0.6, 2), (2, 'TENEMENT', 7, 10, 13, 17, 3, 4, 0.4, 0, 0.8)]),
    'kenwood': (3, 'gold', [(5, 'MANSION', 11, 16, 11, 15, 2, 3, 4.5, 4, 9), (2, 'ROWHOUSE', 6, 8, 12, 15, 3, 3, 2, 0, 0), (2, 'COURT', 16, 20, 16, 20, 4, 6, 1.4, 1.5, 3)]),
    'rzeznie': (0, 'robotnicza', [(5, 'WAREHOUSE', 18, 34, 18, 26, 3, 6, 1, 2, 6), (3, 'SHED', 16, 30, 14, 22, 1, 1, 2, 2, 6), (2, 'FACTORY', 18, 30, 17, 24, 2, 4, 1, 2, 6)]),
    'barakowa': (0, 'robotnicza', [(7, 'COTTAGE', 5, 6.5, 8, 12, 1, 2, 1.2, 0.6, 1.6), (3, 'TWOFLAT', 5.5, 7, 11, 14, 2, 2, 1.0, 0.5, 1.4), (2, 'TENEMENT', 7, 10, 13, 17, 3, 3, 0.4, 0.2, 1)]),
    'beverly': (3, None, [(5, 'HOUSE', 8, 11, 9, 13, 2, 2, 5, 4, 8), (2, 'VILLA', 12, 16, 9, 12, 2, 2, 7, 7, 12), (2, 'BUNGALOW', 6, 7.5, 11, 14, 1, 1, 4, 3, 5)]),
    'miasteczko': (2, 'miasteczko', [(6, 'HOUSE', 7, 10, 8, 12, 1, 2, 5, 5, 11), (3, 'COTTAGE', 5.5, 7, 8, 11, 1, 1, 4, 5, 10)]),
    'rynek': (2, 'miasteczko', [(1, 'COMMERCIAL', 6, 9, 11, 15, 1, 2, 0, 0, 0.6)]),
    'huta': (0, 'robotnicza', [(5, 'FACTORY', 22, 36, 18, 26, 3, 5, 3, 4, 9), (3, 'SHED', 18, 34, 15, 24, 1, 2, 3, 3, 8), (1, 'WAREHOUSE', 18, 26, 16, 22, 2, 4, 2, 3, 8)]),
    'nic': (1, None, []),
}
# główne ulice w dzielnicach mieszkalnych: parter handlowy
HANDEL = {'polonia': 0.75, 'italia': 0.7, 'zachod': 0.6, 'zachodb': 0.6, 'poludnie': 0.7, 'oldtown': 0.6, 'barakowa': 0.6, 'levee': 0.5, 'kenwood': 0.25, 'gold': 0.35, 'beverly': 0.0, 'rivernorth': 0.3, 'chinatown': 0.8, 'miasteczko': 0.0}

# ---------------------------------------------------------------- dzielnice: (typ, nazwa, wielokąt), późniejsze przykrywają wcześniejsze
def P(x0, z0, x1, z1): return [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]


DZIELNICE = [
    ('nic', 'Hrabstwo Cook', P(0, 0, 2640, 2640)),
    # łaty w środku miasta, których nie obejmowała żadna dzielnica (dalsze wpisy je przykrywają)
    ('barakowa', 'Packingtown', P(1310, 2040, 1545, 2130)),
    ('chinatown', 'Chinatown', P(1745, 1700, 1870, 1775)),
    ('rivernorth', 'Fulton Market', P(1600, 1000, 1706, 1170)),
    ('fabryki', 'Goose Island', P(1600, 890, 1690, 1010)),
    ('fabryki', 'Canal Street', P(1636, 1550, 1706, 1706)),
    ('zachodb', 'Pilsen', P(1300, 1556, 1430, 1660)),
    ('zachod', 'West Side', P(560, 740, 960, 1300)),
    ('zachodb', 'Garfield', P(560, 1295, 960, 1700)),
    ('zachod', 'Logan Square', P(960, 540, 1190, 1165)),
    ('zachodb', 'Garfield', P(960, 1165, 1310, 1700)),
    ('polonia', 'Polonia', P(1190, 545, 1620, 1165)),
    ('fabryki', 'Goose Island', [(1540, 500), (1600, 560), (1720, 740), (1780, 800), (1780, 1060), (1700, 1060), (1600, 860), (1540, 700)]),
    ('italia', 'Mała Italia', P(1310, 1165, 1545, 1560)),
    ('obrzeze', 'Near West Side', P(1545, 1165, 1706, 1560)),
    ('fabryki', 'Canal Street', [(1470, 1560), (1640, 1500), (1640, 1700), (1400, 1700), (1310, 1650)]),
    ('zachodb', 'Pilsen', P(960, 1560, 1320, 1700)),
    ('fabryki', 'Dzielnica Rzeczna', P(560, 1700, 1700, 1800)),
    ('rivernorth', 'River North', P(1720, 900, 2010, 1060)),
    ('obrzeze', 'Magnificent Mile', P(2010, 800, 2240, 1060)),
    ('oldtown', 'Old Town', P(1620, 250, 2010, 800)),
    ('rivernorth', 'River North', P(1780, 800, 1895, 900)),
    ('gold', 'Gold Coast', [(1900, 560), (2210, 560), (2210, 740), (2150, 800), (2010, 860), (1900, 860)]),
    ('gold', 'Lincoln Park West', P(1980, 250, 2110, 560)),
    ('wille', 'North Shore', P(1560, 0, 2330, 250)),
    ('loop', 'Loop', P(1750, 1090, 2140, 1560)),
    ('obrzeze', 'South Loop', P(1700, 1560, 2150, 1706)),
    ('levee', 'Levee', P(1860, 1706, 2050, 1870)),
    ('motory', 'Motor Row', P(2050, 1706, 2205, 1870)),
    ('chinatown', 'Chinatown', P(1745, 1770, 1955, 1940)),
    ('barakowa', 'Bridgeport', P(1545, 1706, 1745, 2130)),
    ('poludnie', 'Bronzeville', P(1880, 1868, 2130, 2130)),
    ('kenwood', 'Kenwood', P(2075, 1940, 2250, 2130)),
    ('barakowa', 'Canaryville', P(1545, 1940, 1880, 2130)),
    ('poludnie', 'Englewood', P(1545, 2130, 2130, 2470)),
    ('fabryki', 'Linia kolejowa', P(1550, 2130, 1676, 2560)),
    ('kenwood', 'Hyde Park', P(2020, 2130, 2160, 2380)),
    ('barakowa', 'South Chicago', P(1680, 2380, 2290, 2580)),
    ('huta', 'South Works', P(2290, 2380, 2430, 2640)),
    ('rzeznie', 'Union Stock Yards', P(960, 1800, 1310, 2130)),
    ('barakowa', 'Back of the Yards', P(960, 2130, 1545, 2440)),
    ('fabryki', 'Bubbly Creek', P(1310, 1800, 1545, 2046)),
    ('beverly', 'Beverly', P(1020, 2440, 1560, 2600)),
    ('miasteczko', 'Riverside', P(40, 1000, 540, 1300)),
    ('rynek', 'Riverside', [(170, 1040), (260, 1080), (320, 1170), (330, 1270), (276, 1270), (262, 1190), (220, 1120), (170, 1080)]),
    ('nic', 'Midway', P(566, 1960, 956, 2376)),
    ('nic', 'Hawthorne', P(0, 1810, 556, 2400)),
    ('obrzeze', 'Navy Pier', P(2240, 996, 2456, 1060)),
]

# ---------------------------------------------------------------- nawierzchnie i zieleń: (kafel, zadrzewienie 0-9, wielokąt)
TEREN = [
    (';', 1, P(0, 0, 2640, 2640)),
    ('{', 8, [(0, 0), (1180, 0), (1180, 300), (1010, 420), (880, 450), (740, 560), (640, 700), (480, 740), (430, 880), (220, 960), (0, 980)]),
    (';', 2, [(850, 440), (1180, 280), (1400, 0), (1560, 0), (1560, 250), (1540, 560), (960, 556), (700, 736), (640, 700), (740, 560)]),
    ('"', 3, P(1560, 0, 2320, 250)),
    (';', 6, [(1180, 285), (1286, 252), (1288, 340), (1302, 424), (1400, 482), (1530, 500), (1430, 527), (1330, 472), (1180, 405)]),  # łęgi nad rzeką
    ('(', 0, [(1188, 300), (1276, 268), (1280, 336), (1210, 362)]), ('}', 0, [(1150, 436), (1200, 456), (1236, 500), (1230, 530), (1168, 526), (1140, 500), (1128, 460)]), ('(', 0, [(1250, 500), (1310, 512), (1330, 534), (1250, 534)]),
    ('"', 2, [(1290, 320), (1380, 250), (1470, 210), (1530, 260), (1530, 480), (1400, 470), (1320, 420)]),  # pole golfowe
    ('"', 3, [(2112, 256), (2190, 256), (2196, 420), (2198, 556), (2114, 556), (2106, 440), (2076, 360), (2066, 256)]),  # Lincoln Park
    ('"', 3, P(1078, 748, 1182, 892)),   # Humboldt Park
    ('"', 3, P(968, 1303, 1064, 1482)),  # Garfield Park
    ('"', 2, P(2152, 1170, 2214, 1700)),  # Grant Park
    ('"', 2, P(2206, 1100, 2300, 1700)),
    ('"', 3, [(2166, 2138), (2250, 2138), (2262, 2200), (2270, 2370), (2136, 2370), (2136, 2256), (2166, 2200)]),  # Jackson Park
    ('"', 3, P(2226, 1700, 2300, 2130)),
    ('"', 1, P(1620, 1000, 1700, 1100)) if False else None,
    ('(', 0, [(20, 1300), (140, 1290), (140, 1440), (20, 1470)]), ('}', 0, [(170, 1300), (320, 1290), (320, 1430), (170, 1440)]), ('(', 0, [(350, 1300), (548, 1310), (548, 1480), (350, 1450)]),
    ('}', 0, [(170, 1500), (310, 1470), (330, 1590), (220, 1640), (170, 1560)]), ('(', 0, [(360, 1480), (546, 1520), (546, 1590), (460, 1604), (360, 1580)]), ('(', 0, [(10, 1500), (130, 1500), (140, 1640), (10, 1700)]),
    ('}', 0, [(380, 1640), (540, 1620), (530, 1690), (410, 1730), (380, 1720)]), ('(', 0, [(10, 2100), (160, 2080), (160, 2240), (10, 2260)]), ('}', 0, [(220, 2300), (540, 2300), (540, 2380), (330, 2384), (220, 2400)]),
    ('(', 0, [(10, 2280), (180, 2270), (130, 2380), (10, 2420)]), ('(', 0, [(180, 2480), (400, 2420), (640, 2410), (640, 2630), (180, 2630)]), ('}', 0, [(10, 2520), (40, 2520), (40, 2630), (10, 2630)]),
    (';', 1, P(566, 1966, 956, 2376)),   # lotnisko
    ('o', 0, P(1000, 1890, 1300, 2120)),  # rzeźnie
    ('l', 0, P(2296, 2390, 2420, 2640)),  # huta
    ('o', 0, P(1752, 1108, 2132, 1560)),
    ('l', 1, [(180, 300), (300, 300), (300, 400), (180, 400)]),  # kamieniołom
    ('l', 1, [(680, 2470), (780, 2470), (790, 2570), (670, 2570)]),
]
TEREN = [t for t in TEREN if t]
