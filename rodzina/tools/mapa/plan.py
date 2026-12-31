# Projekt miasta: 2640 x 2640 kafli (5 x 5 km). Wszystko poniżej jest zaplanowane ręcznie: brzeg, rzeka, wzgórza, ulice, dzielnice i miejsca.
from siec import Siec

W = H = 2640

# ---------------------------------------------------------------- woda
BRZEG = [(2345, -80), (2330, 90), (2300, 240), (2262, 390), (2240, 520), (2234, 640), (2250, 770), (2262, 900), (2268, 1050),
         (2276, 1110), (2290, 1300), (2288, 1480), (2264, 1640), (2250, 1790), (2262, 1940), (2284, 2080), (2310, 2200),
         (2340, 2300), (2376, 2400), (2400, 2520), (2412, 2720)]
JEZIORO = BRZEG + [(2800, 2800), (2800, -120)]
RZEKI = [  # (nazwa, punkty z szerokością)
    ('Chicago River', [(2300, 1078, 30), (2150, 1076, 27), (2000, 1070, 26), (1850, 1068, 26), (1716, 1072, 28)]),
    ('North Branch', [(1716, 1072, 26), (1690, 1010, 22), (1650, 930, 20), (1600, 850, 19), (1566, 760, 18), (1520, 660, 17), (1440, 570, 16), (1330, 490, 15),
                      (1210, 430, 14), (1090, 372, 13), (960, 330, 12), (830, 318, 11), (720, 330, 11), (640, 352, 12)]),
    ('South Branch', [(1716, 1072, 26), (1716, 1180, 24), (1712, 1320, 24), (1690, 1440, 24), (1636, 1540, 24), (1540, 1620, 25), (1420, 1680, 26), (1290, 1712, 26),
                      (1140, 1716, 24), (980, 1716, 22), (820, 1740, 21), (660, 1790, 20), (480, 1838, 19), (300, 1862, 18), (120, 1900, 18), (-60, 1950, 18)]),
    ('Bubbly Creek', [(1420, 1680, 16), (1428, 1760, 13), (1420, 1850, 12), (1400, 1920, 11)]),
    ('Potok Cedrowy', [(560, 392, 9), (520, 470, 7), (470, 560, 7), (440, 660, 7), (380, 760, 8), (300, 860, 8), (250, 980, 9), (262, 1100, 9), (300, 1230, 10), (330, 1380, 10), (330, 1540, 11), (350, 1700, 12), (380, 1846, 13)]),
]
STAWY = [  # jeziorka i laguny: (nazwa, wielokąt, wygładzenie)
    ('Jezioro Cedrowe', [(540, 300), (610, 262), (690, 280), (712, 330), (690, 392), (620, 430), (552, 412), (520, 356)]),
    ('Laguna Lincoln Park', [(2150, 470), (2166, 430), (2184, 440), (2180, 520), (2172, 600), (2156, 640), (2142, 590), (2152, 530)]),
    ('Staw Humboldta', [(1106, 688), (1136, 676), (1160, 696), (1152, 714), (1128, 719), (1102, 712)]),
    ('Staw Garfielda', [(1014, 1332), (1038, 1324), (1052, 1344), (1036, 1372), (1008, 1366)]),
    ('Laguna Jackson Park', [(2180, 2210), (2214, 2190), (2236, 2230), (2226, 2300), (2190, 2316), (2168, 2264)]),
    ('Kamieniołom', [(214, 330), (262, 322), (280, 356), (250, 386), (206, 372)]),
    ('Glinianka', [(700, 2496), (752, 2490), (770, 2530), (728, 2556), (690, 2534)]),
]
NABRZEZE = [  # baseny portowe wycięte w brzegu: (x0, z0, x1, z1)
    (2330, 2420, 2420, 2446), (2336, 2480, 2420, 2506), (2350, 2544, 2430, 2570), (2236, 1346, 2300, 1440)]
MOLA = [  # mola i falochrony: ląd z murem wysunięty w jezioro (nazwa, x0, z0, x1, z1, nawierzchnia środka, nawierzchnia brzegu, szerokość brzegu)
    ('Navy Pier', 2240, 1018, 2452, 1050, '=', '=', 0), ('Molo restauracji', 2330, 1050, 2372, 1072, '=', '=', 0), ('Molo North Shore', 2282, 299, 2350, 307, '=', '=', 0), ('Falochron', 2314, 1330, 2322, 1452, 'o', 'o', 0), ('Molo Jackson', 2262, 2119, 2352, 2128, '=', '=', 0)]
PLACE = [(2239, 1010, 2269, 1063, '=')]  # utwardzone place: wejście na molo
PLAZE = [(2210, 420, 2300, 690), (2230, 1880, 2330, 2170)]  # łagodny brzeg z piaskiem

# ---------------------------------------------------------------- ulice
def ulice():
    s = Siec()
    # --- arterie północ-południe
    s.ulica('Outer Drive', 'H', (2190, 330), (2204, 430), (2204, 560), (2202, 700), (2222, 860), (2230, 1000), (2230, 1150), (2222, 1320), (2222, 1480), (2216, 1620), (2204, 1790), (2212, 1920), (2234, 2050), (2254, 2180), r=160, most=True)
    s.ulica('South Shore Drive', 'B', (2254, 2180), (2268, 2300), (2286, 2420), (2290, 2600), r=120)
    s.ulica('Sheridan Road', 'M', (2190, 330), (2204, 250), (2246, 150), (2270, 60), r=70)
    s.ulica('Michigan Avenue', 'P', (2140, 890), (2140, 1706), most=True)
    s.ulica('Michigan Boulevard', 'B', (2140, 1706), (2128, 1860), (2128, 2380), r=100)
    s.ulica('Michigan Avenue', 'B', (2204, 740), (2160, 790), (2140, 890), r=60)
    s.ulica('State Street', 'B', (2020, 470), (2020, 2560), most=True)
    s.ulica('Clark Street', 'M', (1955, 1560), (1955, 860), (1930, 740), (1850, 560), (1800, 400), (1790, 240), r=90, most=True)
    s.ulica('LaSalle Street', 'B', (1895, 740), (1895, 1490), most=True)
    s.ulica('LaSalle Street', 'M', (1895, 1560), (1895, 1706))
    s.ulica('Wells Street', 'M', (1835, 606), (1835, 1706), most=True, el=True)
    s.ulica('Wabash Avenue', 'M', (2080, 860), (2080, 1960), most=True, el=True)
    s.ulica('Franklin Street', 'S', (1792, 1106), (1792, 1560))
    s.ulica('Wacker Drive', 'B', (2140, 1108), (1790, 1104), (1752, 1116), (1748, 1330), (1722, 1470), (1672, 1560), (1642, 1640), (1700, 1706), r=60)
    s.ulica('Halsted Street', 'B', (1545, 500), (1545, 2440), most=True, szyny=True)
    s.ulica('Ashland Avenue', 'B', (1310, 560), (1310, 2440), most=True)
    s.ulica('Western Avenue', 'B', (960, 420), (960, 2560), most=True, szyny=True)
    s.ulica('Crawford Avenue', 'M', (700, 700), (700, 1960), most=True)
    s.ulica('Harlem Avenue', 'R', (470, 760), (560, 860), (560, 1500), (540, 1700), (560, 1960), (560, 2380), r=140, most=True)
    # --- arterie wschód-zachód
    s.ulica('Fullerton Avenue', 'M', (2204, 560), (1545, 560), (1430, 545), (1310, 560), (960, 560), r=120, most=True)
    s.ulica('North Avenue', 'B', (2202, 740), (700, 740), most=True)
    s.ulica('Chicago Avenue', 'M', (2222, 900), (960, 900), most=True, szyny=True)
    s.ulica('Grand Avenue', 'M', (2140, 1010), (1545, 1010), most=True)
    s.ulica('Navy Pier', 'S', (2230, 1010), (2140, 1010))
    s.ulica('Lake Street', 'M', (2140, 1165), (700, 1165), most=True, el=True)
    s.ulica('Madison Street', 'B', (2140, 1295), (560, 1295), most=True, szyny=True)
    s.ulica('Madison Road', 'R', (560, 1295), (440, 1290), (300, 1262), (150, 1240), (-10, 1210), r=120, most=True)
    s.ulica('Congress Parkway', 'P', (2222, 1560), (1700, 1560), most=True)
    s.ulica('Van Buren Street', 'M', (2140, 1490), (1400, 1490), (960, 1490), most=True, el=True)
    s.ulica('Roosevelt Road', 'B', (2216, 1706), (1640, 1706), (1545, 1690), (1470, 1590), (1400, 1560), (960, 1560), r=90, most=True)
    s.ulica('Cermak Road', 'B', (2204, 1800), (960, 1800), (700, 1800), most=True, szyny=True)
    s.ulica('Cermak Road', 'R', (700, 1800), (560, 1740), r=60)
    s.ulica('35th Street', 'M', (2212, 1940), (1545, 1940), (1310, 1940))
    s.ulica('47th Street', 'B', (2246, 2130), (960, 2130), szyny=True)
    s.ulica('63rd Street', 'B', (2280, 2380), (960, 2380))
    s.ulica('63rd Street', 'R', (960, 2380), (560, 2380), (330, 2400), (150, 2470), (60, 2660), r=140)
    # --- przekątne: dawne trakty indiańskie, jak w prawdziwym mieście
    s.ulica('Milwaukee Avenue', 'B', (1748, 1165), (1650, 1040), (1545, 900), (1310, 660), (1130, 500), r=80, most=True, szyny=True)
    s.ulica('Milwaukee Road', 'R', (1130, 500), (1040, 430), (960, 420), (860, 380), (760, 400), (720, 450), r=90, most=True)
    s.ulica('Ogden Avenue', 'B', (1310, 1295), (960, 1560), r=0)
    s.ulica('Ogden Road', 'R', (960, 1560), (820, 1650), (700, 1690), (560, 1740), (420, 1760), (240, 1780), (110, 1800), (-10, 1850), r=120, most=True)
    s.ulica('Blue Island Avenue', 'M', (1545, 1390), (1310, 1650), r=0)
    s.ulica('Archer Avenue', 'B', (2020, 1706), (1900, 1800), (1545, 2030), (1400, 2052), (1340, 2070), (1200, 2210), (960, 2290), r=60)
    s.ulica('Archer Road', 'R', (960, 2290), (800, 2320), (700, 2380), r=90)
    s.ulica('Clybourn Avenue', 'D', (1895, 900), (1720, 740), (1600, 560), (1545, 500), r=60, most=True)
    s.ulica('Lincoln Avenue', 'M', (1886, 640), (1830, 614), (1770, 520), (1700, 400), (1640, 250), r=70)

    # --- Loop: ulice biurowe
    s.ulica('Randolph Street', 'M', (2140, 1230), (1700, 1230), (1430, 1230), most=True)
    s.ulica('Monroe Street', 'M', (2222, 1360), (1748, 1360))
    s.ulica('Adams Street', 'M', (2140, 1425), (1660, 1425), most=True)
    s.ulica('Harrison Street', 'S', (2140, 1632), (1835, 1632))
    s.ulica('Dearborn Street', 'S', (1955, 1560), (1955, 1706))
    s.ulica('Plymouth Court', 'S', (1988, 1490), (1988, 1632))
    s.ulica('Jackson Drive', 'P', (2140, 1490), (2222, 1490), r=0)
    s.ulica('Randolph Drive', 'S', (2140, 1230), (2222, 1230))
    s.ulica('Canal Street', 'D', (1652, 1165), (1660, 1240), (1660, 1390), (1610, 1500), (1545, 1560), r=70)
    s.ulica('Jefferson Street', 'S', (1600, 1165), (1600, 1490), r=0)
    # --- za rzeką: River North, magazyny i galerie, Gold Coast
    s.ulica('Kinzie Street', 'D', (2080, 1040), (1720, 1040), r=0)
    s.ulica('Ohio Street', 'S', (2230, 955), (1780, 955))
    s.ulica('Rush Street', 'S', (2110, 1010), (2110, 860), (2080, 790), (2052, 740), r=60)
    s.ulica('Oak Street', 'S', (2160, 800), (1895, 800))
    s.ulica('Orleans Street', 'D', (1780, 800), (1780, 1040))
    s.ulica('Pearson Street', 'S', (2222, 850), (2020, 850))
    s.ulica('Astor Street', 'S', (2110, 740), (2110, 560))
    s.ulica('Dearborn Parkway', 'S', (1970, 740), (1970, 560))
    s.ulica('Goethe Street', 'S', (2204, 680), (1900, 680))
    s.ulica('Schiller Street', 'S', (2110, 620), (1930, 620), (1880, 630), r=30)
    s.ulica('Lincoln Park West', 'M', (2110, 560), (2100, 460), (2070, 370), (2060, 250), r=120)
    s.ulica('Armitage Avenue', 'S', (2100, 470), (1590, 470), (1545, 500), r=40)
    s.ulica('Sedgwick Street', 'S', (1780, 800), (1780, 650), (1762, 560), r=80)
    s.ulica('Larrabee Street', 'S', (1720, 740), (1710, 560), (1690, 470), r=60)
    s.ulica('Belden Avenue', 'S', (2080, 400), (1700, 400), r=0)
    s.ulica('Webster Avenue', 'S', (2064, 330), (1660, 330))
    s.ulica('Orchard Street', 'S', (1900, 470), (1900, 330))
    s.ulica('Burling Street', 'S', (1990, 470), (1990, 250))
    # --- North Shore: rezydencje na urwisku, drogi kręte
    s.ulica('Diversey Parkway', 'P', (2190, 250), (1540, 250), r=0)
    s.ulica('Astor Lane', 'S', (2170, 250), (2150, 190), (2180, 130), (2250, 90), r=50)
    s.ulica('Ridge Drive', 'S', (2050, 250), (2030, 180), (2070, 110), (2150, 70), (2250, 50), r=60)
    s.ulica('Fisher Lane', 'S', (2030, 176), (1950, 150), (1890, 180), (1830, 160), (1800, 250), r=45)
    s.ulica('Ravine Road', 'R', (1950, 150), (1930, 90), (1850, 56), (1740, 62), (1660, 110), (1640, 180), (1640, 250), r=50)
    s.ulica('Glen Lane', 'S', (1740, 62), (1748, 130), (1720, 190), (1710, 250), r=40)
    s.ulica('Green Bay Road', 'R', (1640, 250), (1540, 250), (1470, 200), (1400, 110), (1380, -10), r=80, most=True)
    s.ulica('Country Club Road', 'R', (1470, 200), (1360, 250), (1290, 330), (1310, 430), (1400, 480), (1545, 500), r=60, most=True)

    # --- Polonia: okolice Milwaukee Avenue
    for x, z0, z1, n in ((1480, 900, 1165, 'Noble Street'), (1430, 545, 1490, 'Racine Avenue'), (1370, 740, 1165, 'Paulina Street'), (1250, 740, 1165, 'Damen Avenue'), (1190, 560, 1165, 'Leavitt Street')):
        s.pion(n, 'S', x, z0, z1)
    s.poziom('Augusta Boulevard', 'S', 820, 1190, 1455)
    s.poziom('Division Street', 'M', 980, 960, 1600)
    s.poziom('Cortez Street', 'S', 1060, 1190, 1545)
    s.poziom('Armitage Avenue', 'S', 650, 960, 1310)
    s.ulica('Humboldt Boulevard', 'P', (1070, 560), (1070, 1295))
    s.pion('Bosworth Avenue', 'S', 1250, 560, 740)
    # --- Mała Italia i Near West Side
    s.poziom('Taylor Street', 'M', 1390, 1310, 1545)
    s.poziom('Polk Street', 'S', 1345, 1310, 1545)
    s.pion('Loomis Street', 'S', 1370, 1295, 1490)
    s.pion('Morgan Street', 'S', 1490, 1165, 1490)
    s.pion('Damen Avenue', 'S', 1250, 1165, 1560)
    s.pion('Leavitt Street', 'S', 1190, 1165, 1560)
    s.poziom('Maxwell Street', 'S', 1530, 1430, 1545)
    s.poziom('18th Street', 'M', 1640, 960, 1320)
    s.pion('Racine Avenue', 'S', 1430, 1490, 1530)
    # --- West Side: bungalowy, park Garfielda, bulwary
    s.pion('Homan Avenue', 'S', 890, 740, 1600)
    s.pion('Kedzie Avenue', 'M', 830, 740, 1650)
    s.pion('Pulaski Road', 'S', 765, 740, 1690)
    s.pion('Cicero Avenue', 'S', 635, 1070, 1490)
    s.poziom('Augusta Street', 'S', 820, 700, 960)
    s.poziom('Division Street', 'S', 980, 560, 960)
    s.poziom('Ohio Street', 'S', 900, 700, 960)
    s.poziom('Kinzie Street', 'S', 1070, 560, 960)
    s.poziom('Washington Boulevard', 'P', 1230, 635, 1070)
    s.poziom('Jackson Boulevard', 'S', 1390, 560, 960)
    s.poziom('Harrison Street', 'S', 1490, 560, 960)
    s.poziom('Fillmore Street', 'S', 1600, 700, 960)
    s.ulica('Garfield Park Drive', 'S', (1070, 1295), (1080, 1400), (1060, 1480), (1070, 1560), r=60)
    # --- Riverside: miasteczko o krętych ulicach na zachodzie
    s.ulica('Main Street', 'M', (300, 1262), (290, 1180), (250, 1110), (190, 1060), r=90, most=True)
    s.ulica('Mill Street', 'S', (150, 1240), (140, 1160), (190, 1060), (230, 1000), r=70)
    s.ulica('Church Street', 'S', (290, 1180), (380, 1150), (430, 1200), (440, 1290), r=60)
    s.ulica('Elm Street', 'S', (250, 1110), (320, 1060), (400, 1070), (430, 1130), (430, 1200), r=60, most=True)
    s.ulica('Oak Lane', 'S', (190, 1060), (110, 1050), (60, 1110), (70, 1180), (140, 1200), r=50)
    s.ulica('Maple Street', 'S', (290, 1180), (210, 1190), (142, 1175), r=50, most=True)
    s.ulica('Station Road', 'S', (430, 1130), (560, 1120), r=40)
    s.ulica('River Lane', 'G', (230, 1000), (186, 920), (210, 830), (300, 780), (470, 760), r=80, most=True)
    # --- wzgórza i lasy na północnym zachodzie
    s.ulica('North Avenue Road', 'R', (700, 740), (600, 720), (520, 740), (470, 760), r=90, most=True)
    s.ulica('Lake Cedar Road', 'R', (720, 450), (700, 520), (640, 600), (600, 720), r=80)
    s.ulica('Serpentyna Wilczej Góry', 'R', (470, 760), (420, 690), (330, 660), (250, 690), (190, 640), (230, 570), (330, 560), (400, 520), (380, 450), (290, 440), (200, 470), (130, 420), (150, 330), (120, 240), (180, 160), (290, 170),
            (390, 220), (450, 170), (560, 150), (680, 190), (760, 260), (770, 330), (760, 400), r=32, most=True)
    s.ulica('Droga do kamieniołomu', 'G', (150, 330), (190, 310), (240, 306), (292, 330), r=30)
    s.ulica('Droga na punkt widokowy', 'G', (290, 170), (300, 120), (260, 80), (200, 70), r=26)
    s.ulica('Leśna przecinka', 'G', (680, 190), (760, 120), (900, 100), (1040, 150), (1090, 240), (1040, 320), (1040, 430), r=60, most=True)
    s.ulica('Droga do tartaku', 'G', (400, 520), (470, 500), (560, 480), (640, 470), (720, 450), r=40, most=True)
    s.ulica('Szosa stanowa', 'R', (120, 240), (40, 220), (-10, 230), r=60)
    # --- południe: Levee, Chinatown, Bronzeville, uniwersytet
    s.pion('Prairie Avenue', 'M', 2180, 1706, 2130)
    s.poziom('18th Street', 'M', 1752, 1960, 2205)
    s.pion('Federal Street', 'S', 1960, 1752, 2130)
    s.poziom('24th Street', 'S', 1868, 1810, 2208)
    s.pion('Wentworth Avenue', 'M', 1880, 1812, 2470)
    s.pion('Princeton Avenue', 'S', 1810, 1860, 1940)
    s.pion('Princeton Avenue', 'S', 1810, 2036, 2130)
    s.pion('Wallace Street', 'S', 1680, 1706, 2130)
    s.pion('Canal Street', 'D', 1620, 1706, 1940)
    s.pion('Lowe Avenue', 'S', 1745, 1706, 2130)
    s.poziom('Garfield Boulevard', 'P', 2250, 1310, 2128)
    s.poziom('43rd Street', 'S', 2036, 1550, 2240)
    s.poziom('51st Street', 'S', 2190, 1545, 2128)
    s.pion('Wabash Avenue', 'S', 2075, 1960, 2250)
    
    s.poziom('59th Street', 'S', 2316, 1545, 2020)
    s.pion('Princeton Avenue', 'S', 1810, 2130, 2380)
    s.pion('Normal Avenue', 'S', 1680, 2130, 2560)
    s.pion('Union Avenue', 'S', 1745, 2130, 2380)
    s.poziom('69th Street', 'M', 2470, 1310, 2290)
    s.pion('Stony Island Avenue', 'M', 2160, 2380, 2600)
    s.poziom('79th Street', 'S', 2560, 1680, 2292)
    s.pion('Cottage Grove Avenue', 'M', 2090, 2380, 2560)
    s.ulica('Dorchester Avenue', 'S', (2222, 2380), (2226, 2560), r=0)
    # --- rzeźnie i Back of the Yards
    s.poziom('Exchange Avenue', 'D', 2040, 960, 1310)
    s.pion('Packers Avenue', 'D', 1130, 1880, 2130)
    s.poziom('Pershing Road', 'D', 1880, 960, 1310)
    s.pion('Damen Avenue', 'S', 1240, 2130, 2440)
    s.pion('Hoyne Avenue', 'S', 1170, 2130, 2440)
    s.pion('Rockwell Street', 'S', 1030, 2256, 2440)
    s.pion('Loomis Boulevard', 'S', 1390, 2130, 2440)
    s.pion('Racine Avenue', 'S', 1466, 2046, 2440)
    s.poziom('Garfield Street', 'S', 2250, 1170, 1310)
    s.poziom('67th Street', 'S', 2440, 1030, 1545)
    # --- wzgórze Beverly: spokojne domy na grzbiecie
    s.ulica('Longwood Drive', 'S', (1310, 2440), (1300, 2520), (1240, 2570), (1130, 2580), (1050, 2540), (1030, 2440), r=60)
    s.ulica('Prospect Avenue', 'S', (1300, 2520), (1400, 2550), (1480, 2520), (1545, 2470), (1545, 2440), r=50)
    s.ulica('Hill Lane', 'S', (1170, 2440), (1180, 2510), (1130, 2580), r=40)
    # --- port i huta na południowym wschodzie
    s.ulica('Commercial Avenue', 'D', (2290, 2470), (2330, 2466), r=0)
    # --- lotnisko, tor i wieś na południowym zachodzie
    s.ulica('Airport Drive', 'M', (560, 2140), (640, 2140), (700, 2170), (700, 2380), r=40)
    s.ulica('Hawthorne Road', 'R', (560, 1960), (440, 1980), (330, 2030), (230, 2030), (110, 1990), (60, 1900), (110, 1800), r=80, most=True)
    s.ulica('Tor wyścigowy', 'M', (330, 2030), (320, 2100), (330, 2180), r=40)
    s.ulica('Farm Road', 'G', (230, 2030), (180, 2130), (200, 2260), (150, 2360), (150, 2470), r=70)
    s.ulica('Farm Road', 'G', (200, 2260), (330, 2290), (560, 2280), r=70)
    s.ulica('Prairie Road', 'G', (240, 1780), (230, 1660), (150, 1560), (160, 1420), (150, 1240), r=80, most=True)
    s.ulica('Prairie Road', 'G', (160, 1480), (300, 1450), (430, 1480), (560, 1500), r=80, most=True)
    s.ulica('Mill Road', 'G', (560, 1600), (460, 1620), (380, 1600), (240, 1690), r=60, most=True)
    s.ulica('Pershing Road', 'R', (960, 1880), (840, 1900), (700, 1960), (560, 1960), r=70)
    s.ulica('Kedzie Avenue', 'S', (830, 1800), (836, 1900), r=0)
    s.ulica('Glinianka', 'G', (820, 2390), (810, 2460), (780, 2510), r=30)
    s.ulica('Szosa południowa', 'R', (960, 2560), (900, 2600), (880, 2660), r=60)
    s.ulica('Szosa południowa', 'R', (960, 2560), (1000, 2556), (1050, 2540), r=30)
    s.ul = [u for u in s.ul if u]
    return s


# ---------------------------------------------------------------- kolej towarowa i dalekobieżna na nasypie: (nazwa, punkty, promień łuku, szerokość nasypu)
TORY = [
    ('Linia zachodnia', [(-10, 2044), (200, 1964), (400, 1904), (560, 1836), (700, 1766), (1290, 1764), (1480, 1764), (1580, 1740), (1622, 1660), (1630, 1500), (1630, 1360)], 90, 7),
    ('Linia południowa', [(1580, 1770), (1586, 1850), (1590, 2060), (1612, 2200), (1612, 2660)], 80, 7),
    ('Bocznica rzeźni', [(1340, 1766), (1290, 1800), (1276, 1880), (1276, 2020)], 50, 5),
]
