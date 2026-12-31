# Parki: każdy ma swój projekt — granice, alejki, polany, urządzenia i drzewa. W parku nie stoją kamienice; domy patrzą na niego przez ulicę.
#   alejka: (połowa szerokości, nawierzchnia, szpaler, punkty); nawierzchnia 0 żwir, 1 płyty; szpaler: odstęp drzew wzdłuż alejki (0 = bez); pierwszy punkt = ostatni: pętla
#   rzecz:  (rodzaj działki z place.py, x, z, szerokość frontu, głębokość, front, odmiana)
import math, random
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
import plan

STR = {'N': (0, -1), 'S': (0, 1), 'E': (1, 0), 'W': (-1, 0)}


def P(x0, z0, x1, z1): return [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]


def elipsa(x, z, a, b, n=20): return [(x + a * math.cos(2 * math.pi * i / n), z + b * math.sin(2 * math.pi * i / n)) for i in range(n)] + [(x + a, z)]


def kwatera(x0, z0, x1, z1, srodek, promien, naroza=True, odm=0, gaje=0.35):
    """regularny park śródmiejski: osie, przekątne i okrągły plac na środku"""
    cx, cz = srodek
    A = [(1.5, 1, 6.5, [(x0 - 1, cz), (cx, cz)]), (1.5, 1, 6.5, [(cx, cz), (x1 + 1, cz)]), (1.5, 1, 6.5, [(cx, z0 - 1), (cx, cz)]), (1.5, 1, 6.5, [(cx, cz), (cx, z1 + 1)])]
    if naroza:
        A += [(1.0, 0, 0, [(a, b), ((a * 2 + cx) / 3, (b + cz * 2) / 3 if abs(b - cz) > abs(a - cx) else (b * 2 + cz) / 3), (cx, cz)]) for a in (x0, x1) for b in (z0, z1)]
    A.append((promien, 1, 0, [(cx, cz)]))
    return A, [('RONDO', cx, cz, promien * 2 - 1, promien * 2 - 1, 'W', odm)]


def ploty(p):
    """ogrodzenie wzdłuż łamanej: jedna działka PLOT na odcinek"""
    o = []
    for (ax, az), (bx, bz) in zip(p[:-1], p[1:]):
        l = math.hypot(bx - ax, bz - az)
        o.append(('PLOT', (ax + bx) / 2, (az + bz) / 2, l, 1.0, ((bz - az) / l, -(bx - ax) / l), 0))
    return o


PARKI = []


def park(nazwa, granica, alejki, rzeczy, polany=(), gaj=0.5, wierzby=True):
    PARKI.append(dict(nazwa=nazwa, gr=granica, al=alejki, rz=rzeczy, pol=list(polany), gaj=gaj, wierzby=wierzby))


# --- Garfield Park: staw, oranżeria, muszla i fontanna
park('Garfield Park', [P(962, 1299, 1088, 1492)],
     [(1.5, 1, 6.0, [(964, 1424), (1018, 1424)]), (1.5, 1, 6.0, [(1018, 1424), (1046, 1424), (1072, 1419)]), (9.0, 1, 0, [(1018, 1424)]),
      (1.2, 0, 7.0, [(1018, 1300), (1015, 1314), (1002, 1328), (996, 1350), (1001, 1374), (1013, 1394), (1018, 1424)]),
      (1.1, 0, 0, [(1015, 1314), (1034, 1315), (1051, 1322), (1059, 1344), (1052, 1368), (1034, 1382), (1014, 1382), (1001, 1374)]),
      (1.2, 0, 7.0, [(1018, 1424), (1019, 1450), (1016, 1470), (1015, 1488)]),
      (1.0, 0, 8.0, [(966, 1303), (975, 1318), (978, 1352), (976, 1392), (979, 1424), (977, 1454), (975, 1472), (966, 1485)]),
      (1.0, 0, 0, [(1019, 1450), (1034, 1460), (1046, 1474), (1053, 1483)]), (1.0, 0, 0, [(1059, 1344), (1072, 1348)]), (1.2, 0, 0, [(1022, 1412), (1032, 1404), (1040, 1402)])],
     [('RONDO', 1018, 1424, 17, 17, 'W', 0), ('MUSZLA', 997, 1443, 18, 15, 'E', 0), ('PLACZABAW', 997, 1469, 14, 12, 'E', 0), ('OGROD', 1040, 1438, 20, 13, 'N', 0), ('POMOST', 1012, 1352, 9, 9, 'E', 0), ('PERGOLA', 987, 1408, 12, 5, 'E', 0)],
     [(988, 1335, 9), (1045, 1455, 9)])
# --- Humboldt Park: przystań wioślarska nad stawem i wielki trawnik po drugiej stronie ulicy
park('Humboldt Park', [P(1072, 652, 1192, 737)],
     [(1.1, 0, 7.5, [(1093, 700), (1099, 680), (1114, 670), (1136, 666), (1160, 672), (1171, 692), (1168, 714), (1152, 725), (1126, 727), (1102, 722), (1093, 700)]),
      (1.2, 0, 6.5, [(1130, 656), (1131, 667)]), (1.0, 0, 0, [(1078, 656), (1086, 668), (1099, 680)]), (1.0, 0, 0, [(1186, 656), (1176, 668), (1166, 680)]), (1.2, 0, 0, [(1130, 727), (1130, 734)]), (1.0, 0, 0, [(1171, 700), (1187, 700)]), (1.0, 0, 0, [(1091, 700), (1093, 700)])],
     [('POMOST', 1100.5, 700, 9, 9, 'E', 1), ('PERGOLA', 1150, 661, 14, 5, 'S', 0)], [(1180, 722, 7)])
park('Humboldt Park', [P(1072, 745, 1192, 897)],
     [(1.6, 1, 6.0, [(1130, 747), (1130, 822)]), (1.6, 1, 6.0, [(1130, 822), (1130, 895)]), (1.3, 1, 7.0, [(1077, 822), (1130, 822)]), (1.3, 1, 7.0, [(1130, 822), (1188, 822)]), (10.0, 1, 0, [(1130, 822)]),
      (1.1, 0, 7.5, elipsa(1130, 822, 36, 46)), (1.0, 0, 0, [(1078, 750), (1084, 778), (1098, 796), (1104, 791)]), (1.0, 0, 0, [(1186, 750), (1181, 780), (1166, 796), (1157, 791)])],
     [('RONDO', 1130, 822, 19, 19, 'S', 1), ('OGROD', 1104, 766, 20, 14, 'E', 1), ('PLACZABAW', 1158, 764, 15, 13, 'N', 0), ('BOISKO', 1096, 873, 27, 26, 'N', 0), ('KORT', 1164, 874, 26, 22, 'N', 0), ('MUSZLA', 1150, 838, 17, 15, 'N', 0)],
     [(1110, 805, 13), (1150, 800, 11), (1112, 842, 12)])
# --- Lincoln Park: długa promenada nad laguną, palmiarnia i polany
park('Lincoln Park', [[(2092, 256), (2206, 256), (2204, 557), (2113, 557), (2104, 470), (2094, 425), (2092, 380)]],
     [(1.6, 1, 6.5, [(2140, 258), (2139, 292), (2141, 330)]), (1.6, 1, 6.5, [(2141, 330), (2136, 368), (2129, 404), (2132, 440), (2138, 480), (2134, 520), (2131, 554)]), (10.0, 1, 0, [(2141, 330)]),
      (1.1, 0, 0, [(2198, 262), (2184, 288), (2166, 312), (2141, 330)]), (1.1, 0, 0, [(2141, 330), (2160, 356), (2170, 384), (2168, 408), (2170, 419), (2186, 428), (2191, 452), (2190, 500), (2187, 555)]),
      (1.1, 0, 0, [(2132, 440), (2142, 424), (2156, 416), (2170, 419)]), (1.0, 0, 0, [(2103, 446), (2118, 446), (2132, 440)]), (1.0, 0, 0, [(2097, 262), (2112, 274), (2128, 284), (2139, 292)]), (1.0, 0, 0, [(2112, 510), (2124, 506), (2135, 508)]), (1.2, 0, 0, [(2168, 404), (2176, 404)])],
     [('RONDO', 2141, 330, 19, 19, 'S', 2), ('BOISKO', 2112, 330, 28, 26, 'E', 0), ('PLACZABAW', 2113, 297, 15, 13, 'E', 0), ('KORT', 2114, 361, 24, 22, 'E', 0), ('OGROD', 2151, 397, 20, 14, 'S', 2), ('MUSZLA', 2171, 338, 18, 15, 'W', 0), ('POMOST', 2146, 490, 9, 9, 'E', 1), ('PERGOLA', 2120, 480, 14, 5, 'E', 0)],
     [(2160, 290, 12), (2122, 420, 12), (2117, 535, 9)])
park('Lincoln Park', [P(2110, 562, 2206, 655)],
     [(1.2, 0, 7.0, [(2130, 564), (2133, 590), (2139, 622), (2147, 642), (2158, 648), (2169, 640), (2178, 618), (2184, 590), (2187, 564)]), (1.0, 0, 0, [(2114, 600), (2134, 600)]), (1.0, 0, 0, [(2182, 600), (2198, 600)]), (1.0, 0, 0, [(2139, 628), (2126, 634), (2114, 632)])],
     [('POMOST', 2146.5, 606, 9, 9, 'E', 0)], [(2122, 584, 8)])
# --- Grant Park: regularny park nad jeziorem, każda kwatera inna
for z0, z1, cz, odm in ((1096, 1224, 1160, 0), (1234, 1354, 1294, 3), (1494, 1552, 1523, 1), (1566, 1650, 1608, 2)):
    x1 = 2218 if z0 < 1300 else 2214 if z0 < 1500 else 2210
    al, rz = kwatera(2147, z0, x1, z1, (2182, cz), 11 if z1 - z0 > 70 else 9, True, odm)
    if z1 - z0 > 100:
        al += [(1.1, 0, 7.5, [(2160, z0 + 2), (2160, z1 - 2)]), (1.1, 0, 7.5, [(2205, z0 + 2), (2205, z1 - 2)])]
        rz += [('OGROD', 2182 + s, cz + t, 20, 16, 'S' if t < 0 else 'N', odm) for s, t in ((0, -34), (0, 34)) if 0] + [('OGROD', 2171, cz - 26, 17, 24, 'E', odm), ('OGROD', 2193, cz + 26, 17, 24, 'W', odm)]
    if z0 == 1096:  # od północy rzeka: ścieżka nad samym brzegiem spina alejki
        al.append((1.3, 1, 7.0, [(2146, 1096.5), (2182, 1095.5), (2219, 1096.5)]))
        rz += [('MUSZLA', 2193, 1122, 20, 17, 'W', 0)]
    park('Grant Park', [P(2144, z0 - 2, 2228, z1 + 2)], al, rz, [(2182, cz, 16)] if z1 - z0 > 100 else [], 0.3)
park('Grant Park', [P(2144, 1362, 2226, 1484)],
     [(1.2, 0, 6.5, [(2197, 1364), (2197, 1482)]), (1.2, 1, 6.5, [(2148, 1378), (2197, 1378), (2214, 1378)]), (1.2, 1, 6.5, [(2148, 1470), (2197, 1470), (2212, 1470)]), (6.5, 1, 0, [(2197, 1424)]), (1.1, 1, 0, [(2197, 1424), (2214, 1424)])],
     [('RONDO', 2197, 1424, 12, 12, 'W', 3)], [], 0.4)
# --- brzeg jeziora: promenada od rzeki aż po Jackson Park
NAB = [(2265, 1098), (2267, 1112), (2275, 1170), (2280, 1230), (2282, 1290), (2281, 1328), (2272, 1338), (2250, 1339), (2234, 1344), (2232.6, 1360), (2232.4, 1400), (2232.6, 1430), (2238, 1446), (2256, 1448), (2276, 1452), (2279, 1480),
       (2272, 1540), (2262, 1600), (2254, 1650), (2246, 1710), (2241, 1760), (2240, 1800), (2243, 1850), (2248, 1910), (2254, 1950), (2258, 1968), (2262, 2000), (2268, 2050), (2274, 2090), (2276, 2114), (2279, 2130), (2284, 2140)]
park('Bulwar nad jeziorem', [[(2226, 1084), (2300, 1084), (2300, 2136), (2246, 2136), (2222, 1950), (2214, 1800), (2222, 1650), (2228, 1480), (2229, 1300)]],
     [(1.5, 1, 7.0, NAB)] + [(1.0, 0, 0, q) for q in ([(2234, 1160), (2254, 1164), (2274, 1168)], [(2232, 1228), (2256, 1230), (2280, 1230)], [(2230, 1298), (2256, 1296), (2282, 1294)], [(2230, 1490), (2254, 1486), (2278, 1484)], [(2226, 1558), (2246, 1560), (2268, 1562)],
                                                        [(2222, 1640), (2240, 1646), (2255, 1646)], [(2216, 1712), (2230, 1714), (2246, 1712)], [(2212, 1870), (2228, 1872), (2245, 1872)], [(2220, 1936), (2236, 1940), (2252, 1938)], [(2238, 2036), (2252, 2040), (2266, 2036)])] + [(7.0, 1, 0, [(2256, 1230)]), (6.0, 1, 0, [(2246, 1560)])],
     [('RONDO', 2256, 1230, 13, 13, 'E', 3), ('RONDO', 2246, 1560, 11, 11, 'E', 1), ('PLACZABAW', 2250, 1268, 15, 13, 'W', 0), ('MUSZLA', 2256, 1194, 18, 15, 'E', 0), ('PERGOLA', 2262, 1512, 16, 5, 'E', 0), ('KORT', 2246, 1516, 24, 22, 'W', 0), ('BOISKO', 2250, 1124, 28, 26, 'W', 0), ('OGROD', 2243, 1600, 18, 14, 'E', 1)],
     [(2256, 1310, 14), (2262, 1468, 10), (2238, 1680, 8), (2232, 1820, 9), (2238, 1900, 9), (2254, 2070, 9)], 0.42)
# --- Jackson Park: wielka laguna
park('Jackson Park', [P(2134, 2134, 2268, 2374)],
     [(1.2, 0, 7.0, [(2162, 2262), (2165, 2236), (2174, 2212), (2194, 2187), (2216, 2183), (2233, 2200), (2241, 2230), (2240, 2262), (2234, 2296), (2216, 2320), (2192, 2324), (2172, 2304), (2162, 2262)]),
      (1.5, 1, 6.0, [(2192, 2137), (2192, 2160)]), (1.4, 0, 6.5, [(2192, 2160), (2194, 2187)]), (8.0, 1, 0, [(2192, 2160)]), (1.4, 0, 6.5, [(2204, 2322), (2203, 2347)]), (1.5, 1, 6.0, [(2203, 2347), (2203, 2372)]), (8.0, 1, 0, [(2203, 2347)]),
      (1.1, 0, 0, [(2137, 2139), (2152, 2160), (2166, 2184), (2182, 2200)]), (1.2, 0, 7.0, [(2137, 2262), (2162, 2262)]), (1.0, 0, 0, [(2138, 2370), (2160, 2354), (2182, 2350), (2203, 2347)]), (1.0, 0, 0, [(2203, 2347), (2226, 2356), (2252, 2369)]), (1.0, 0, 0, [(2241, 2240), (2249, 2240)])],
     [('RONDO', 2192, 2160, 15, 15, 'N', 0), ('RONDO', 2203, 2347, 15, 15, 'S', 2), ('POMOST', 2167.5, 2262, 9, 9, 'E', 1), ('OGROD', 2150, 2226, 22, 16, 'S', 0), ('PERGOLA', 2150, 2244, 16, 5, 'N', 0), ('MUSZLA', 2216, 2160, 18, 15, 'W', 0), ('BOISKO', 2153, 2330, 28, 26, 'E', 0), ('PLACZABAW', 2149, 2284, 15, 13, 'E', 0), ('KORT', 2238, 2342, 24, 22, 'W', 0)],
     [(2152, 2200, 11), (2170, 2170, 9), (2182, 2362, 8)])


# --- Washington Square: dwie kwatery przecięte Clark Street
for x0, x1, odm in ((1902, 1949, 1), (1960, 2012, 2)):
    al, rz = kwatera(x0, 861, x1, 895, ((x0 + x1) / 2, 878), 7.5, True, odm)
    del al[2]  # od północy są podwórka, a nie ulica
    park('Washington Square', [P(x0 - 2, 858, x1 + 2, 897)], al, rz, [], 0.4)
# --- bulwar nad rzeką wzdłuż Wacker Drive: wąski pas zieleni między ulicą a murem nabrzeża, przecięty mostami
for q, dod in (([(1734.5, 1167), (1735, 1196), (1734.5, 1226)], [('PERGOLA', 1739, 1196, 14, 5, 'W', 0)]), ([(1734, 1236), (1734, 1262), (1733.5, 1288)], []),
               ([(1733, 1301), (1731, 1330), (1727, 1356), (1722, 1382), (1717, 1418)], []), ([(1711, 1431), (1706, 1450), (1703, 1464)], [])):
    x0, x1, z0, z1 = min(a for a, _ in q) - 9, max(a for a, _ in q) + 9, q[0][1] - 3, q[-1][1] + 3
    park('Bulwar nad rzeką', [[(q[0][0] - 8.5, z0), (q[0][0] + 9.5, z0)] + [(a + 9.5, b) for a, b in q[1:-1]] + [(q[-1][0] + 9.5, z1), (q[-1][0] - 8.5, z1)] + [(a - 8.5, b) for a, b in q[-2:0:-1]]], [(1.4, 1, 6.0, q)], dod, [], 0.25, False)
# --- trójkątny skwer u zbiegu Michigan Avenue i Outer Drive
park('Skwer przy Michigan', [[(2203, 754), (2207, 754), (2211, 802), (2168, 802), (2168, 793)]],
     [(1.2, 1, 5.5, [(2204, 758), (2200, 772), (2196, 787)]), (1.2, 1, 5.5, [(2175, 798), (2186, 792), (2196, 787)]), (1.2, 1, 0, [(2196, 787), (2203, 793), (2208, 799)]), (6.0, 1, 0, [(2196, 787)])], [('RONDO', 2196, 787, 11, 11, 'S', 3)], [], 0.4, False)
# --- brzeg na północ od mola: promenada, plaże, łaźnia i zatoczki z ławkami
NABN = [(2239, 1011), (2239, 994), (2243, 975), (2247, 940), (2244, 890), (2240, 840), (2235, 790), (2230, 745), (2225, 705), (2221, 690), (2221, 660), (2225, 625), (2225, 590), (2222, 550), (2222, 510), (2225, 470), (2230, 425), (2239, 380), (2248, 345), (2258, 312), (2266, 285), (2270, 262)]
park('Promenada nad jeziorem', [[(2208, 1012), (2272, 1012), (2272, 900), (2262, 800), (2252, 720), (2246, 640), (2250, 560), (2262, 460), (2290, 360), (2312, 258), (2198, 258), (2194, 330), (2202, 420), (2204, 560), (2204, 690), (2212, 760), (2222, 850), (2228, 940)]],
     [(1.5, 1, 7.0, NABN)] + [(1.0, 0, 0, q) for q in ([(2229, 900), (2238, 902), (2245, 900)], [(2222, 800), (2229, 802), (2236, 800)], [(2211, 712), (2218, 712), (2226, 713)], [(2208, 562), (2215, 560), (2221.6, 560)], [(2207, 470), (2215, 468), (2225, 470)],
                                                       [(2204, 380), (2220, 384), (2239, 380)], [(2200, 312), (2226, 316), (2258, 312)], [(2208, 262), (2236, 268), (2268, 274)], [(2258, 312), (2270, 306), (2283, 303)])],
     [('PLAZA', 2236, 470, 40, 13, 'E', 0), ('PLAZA', 2229.6, 548, 40, 10, 'E', 1), ('PLAZA', 2231, 508, 28, 10, 'E', 2), ('RONDO', 2226, 350, 15, 15, 'E', 1), ('BOISKO', 2222, 290, 26, 26, 'E', 0), ('PLACZABAW', 2222, 416, 13, 13, 'E', 0), ('MUSZLA', 2256, 348, 18, 15, 'W', 0),
      ('PERGOLA', 2246, 960, 16, 5, 'E', 0)],
     [(2244, 420, 9), (2270, 340, 11), (2238, 640, 10)], 0.4)
# --- plaża na południu, naprzeciw Jackson Parku
NABS = [(2284, 2140), (2283, 2170), (2288, 2205), (2294, 2240), (2302, 2275), (2313, 2310), (2326, 2342), (2338, 2372)]
park('Plaża Jackson', [[(2250, 2140), (2300, 2137), (2312, 2200), (2330, 2270), (2356, 2340), (2372, 2378), (2284, 2378), (2272, 2280), (2262, 2200)]],
     [(1.5, 1, 7.0, NABS)] + [(1.0, 0, 0, q) for q in ([(2266, 2212), (2277, 2214), (2289.5, 2212)], [(2274, 2290), (2290, 2292), (2306.5, 2290)], [(2284, 2362), (2308, 2366), (2335, 2365)])],
     [('PLAZA', 2291.6, 2170, 36, 10, 'E', 1), ('PLAZA', 2303, 2220, 36, 10, 'E', 0), ('RONDO', 2284, 2250, 13, 13, 'E', 2), ('KORT', 2291, 2314, 24, 22, 'W', 0), ('BOISKO', 2300, 2344, 24, 24, 'W', 0), ('PLACZABAW', 2300, 2371, 13, 9, 'S', 0)],
     [(2296, 2268, 9), (2322, 2362, 8)], 0.4)
# --- cmentarz na północnym zachodzie: brama od Western Avenue, aleja do kaplicy, kwatery bogate przy alei i biedne przy płocie
park('Cmentarz Świętej Rozalii', [[(966, 429), (1022, 429), (1044, 436), (1064, 448), (1093, 471), (1125, 495), (1130, 507), (1151, 527), (1151, 534), (966, 534)]],
     [(1.7, 0, 6.5, [(966, 482), (1000, 482), (1036, 482), (1060, 482)]), (1.2, 0, 0, [(1060, 482), (1084, 488), (1104, 504), (1112, 520)]), (1.1, 0, 7.5, [(1000, 440), (1000, 482), (1000, 526)]), (1.1, 0, 7.5, [(1036, 444), (1036, 482), (1036, 526)]), (1.0, 0, 0, [(972, 526), (1000, 526), (1036, 526), (1074, 526), (1112, 526)]), (5.5, 0, 0, [(1060, 482)])],
     [('CMENTARZ', 984.6, 465, 26, 24, 'S', 1), ('CMENTARZ', 984.6, 499, 26, 24, 'N', 0), ('CMENTARZ', 1018, 466, 28, 24, 'S', 1), ('CMENTARZ', 1018, 498, 28, 24, 'N', 1), ('CMENTARZ', 1018, 516, 30, 9, 'S', 0), ('CMENTARZ', 1054, 510, 28, 22, 'N', 2), ('CMENTARZ', 1050, 462.4, 19, 15, 'S', 0), ('CMENTARZ', 1088, 508, 26, 24, 'W', 2),
      ('PLOT', 969.6, 482, 96, 1.0, 'W', 1)] + ploty([(969.6, 434), (1018, 434), (1039, 439.5), (1058, 450), (1087, 473.5), (1118, 497.5), (1123, 509), (1143, 528), (1143, 531.2), (969.6, 531.2)]),
     [], 0.12, False)
# --- pole golfowe klubu Skokie: tee, pasy skoszonej trawy, greeny z chorągiewkami i bunkry
park('Pole golfowe Skokie', [[(1300, 322), (1384, 256), (1470, 218), (1526, 264), (1526, 474), (1402, 464), (1326, 416)]],
     [(1.0, 0, 0, [(1384, 262), (1376, 290), (1346, 322), (1338, 360), (1346, 400), (1372, 432)]), (1.0, 0, 0, [(1372, 432), (1410, 440), (1450, 436), (1494, 446)]), (1.0, 0, 0, [(1494, 446), (1506, 400), (1500, 350), (1508, 300), (1490, 256)]), (1.0, 0, 0, [(1384, 262), (1420, 262), (1456, 244), (1490, 256)])],
     [('GOLF', 1394, 292, 12, 10, 'S', 1), ('GOLF', 1396, 338, 15, 62, 'S', 2), ('GOLF', 1396, 388, 26, 24, 'N', 0), ('GOLF', 1432, 400, 12, 10, 'N', 1), ('GOLF', 1432, 344, 15, 78, 'N', 2), ('GOLF', 1432, 288, 26, 24, 'S', 0), ('GOLF', 1470, 282, 12, 10, 'S', 1), ('GOLF', 1470, 330, 15, 72, 'S', 2), ('GOLF', 1470, 384, 26, 24, 'N', 0),
      ('GOLF', 1360, 330, 15, 40, 'N', 2), ('GOLF', 1366, 382, 24, 22, 'N', 0)],
     [(1396, 340, 24), (1432, 344, 24), (1470, 340, 24), (1414, 420, 9)], 0.26, False)


def lagodna(p, co=1.6):
    """krzywa Catmulla-Roma przez podane punkty; proste odcinki zostają proste"""
    p = [np.array(q, float) for q in p]
    if len(p) < 3:
        return p if len(p) == 1 else [p[0] + (p[1] - p[0]) * t for t in np.linspace(0, 1, max(2, int(np.hypot(*(p[1] - p[0])) / 6) + 1))]
    petla = np.hypot(*(p[0] - p[-1])) < 1e-6
    q = [p[-2] if petla else p[0] * 2 - p[1]] + p + [p[1] if petla else p[-1] * 2 - p[-2]]
    o = [p[0]]
    for i in range(1, len(q) - 2):
        a, b, c, d = q[i - 1:i + 3]
        n = max(1, int(np.hypot(*(c - b)) / co))
        for k in range(1, n + 1):
            t = k / n
            o.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return o


def rezerwuj(D, W, H, uw):
    """zajmuje teren parków, zanim powstaną pierzeje (raster: -9500)"""
    D.parkm = np.zeros((H, W), np.uint16)
    for nr, k in enumerate(PARKI):
        im = Image.new('L', (W, H), 0)
        d = ImageDraw.Draw(im)
        for g in k['gr']:
            d.polygon([(x - 0.5, z - 0.5) for x, z in g], fill=1)
        m = (np.array(im) > 0) & (D.wk > 0.0)
        e, _ = nd.label(m)  # zostaje największy kawałek: ulica na skraju obrysu nie wciąga sąsiedniego kwartału
        roz = np.bincount(e.ravel())
        roz[0] = 0
        m = e == roz.argmax() if k['nazwa'] != 'Bulwar nad jeziorem' else m
        # wąskie resztki między obrysem parku a ulicą, na których nic się nie zmieści, też należą do parku
        rz, rx = np.nonzero(m)
        z0, z1, x0, x1 = max(0, rz.min() - 14), min(H, rz.max() + 15), max(0, rx.min() - 14), min(W, rx.max() + 15)
        M = m[z0:z1, x0:x1]
        wol = (D.wk[z0:z1, x0:x1] > 0) & (D.sd[z0:z1, x0:x1] < -1) & (D.parkm[z0:z1, x0:x1] == 0) & (D.id[z0 * D.K:z1 * D.K:D.K, x0 * D.K:x1 * D.K:D.K] == 0) & ~M
        dalej = nd.distance_transform_edt(~M)
        wol &= dalej < 13
        gr = np.pad(wol, 1)
        gr = nd.distance_transform_edt(gr)[1:-1, 1:-1] > 4.2  # tu zmieści się dom albo działka
        wol &= ~(nd.distance_transform_edt(~gr) < 5.4) if gr.any() else True
        e, _ = nd.label(wol | M)
        m[z0:z1, x0:x1] |= wol & (e == e[tuple(np.argwhere(M)[0])]) if k['nazwa'] != 'Bulwar nad jeziorem' else wol & (dalej < 6)
        D.parkm[m] = nr + 1
    P2 = np.repeat(np.repeat(D.parkm > 0, D.K, 0), D.K, 1)
    D.id[P2 & (D.id == 0)] = -9500


def dociagnij(D, log=print):
    """alejki dużych parków dochodzą do chodnika albo do sąsiedniej alejki, zamiast urywać się na trawie"""
    pr = lambda A, x, z: float(nd.map_coordinates(A, [[z - 0.5], [x - 0.5]], order=1, mode='nearest')[0])
    wsz = [(hw, np.array(lagodna(p)), p) for k in PARKI for hw, _, _, p in k['al']]
    rz = [(r[1], r[2], r[3], r[4], np.array(STR[r[5]] if isinstance(r[5], str) else r[5], float)) for k in PARKI for r in k['rz'] if r[0] != 'PLOT']

    def odl(e, bez):
        o, gdzie = 99.0, None
        for hw, q, p in wsz:
            if p is bez or np.hypot(*(q - e).T).min() > 26:
                continue
            if len(q) == 1:
                c = q[0]
            else:
                a, u = q[:-1], q[1:] - q[:-1]
                t = np.clip(((e - a) * u).sum(1) / np.maximum(1e-9, (u * u).sum(1)), 0, 1)
                b = a + u * t[:, None]
                c = b[np.hypot(*(b - e).T).argmin()]
            d = np.hypot(*(c - e)) - hw
            if d < o:
                o, gdzie = d, c
        return o, gdzie

    def zajete(x, z, m):
        return any(abs((x - a) * -n[1] + (z - b) * n[0]) < w / 2 + m and abs((x - a) * n[0] + (z - b) * n[1]) < d / 2 + m for a, b, w, d, n in rz)
    ile = 0
    for k in PARKI:
        for nr, (hw, naw, szp, p) in enumerate(k['al']):
            if len(p) < 2 or np.hypot(*(np.array(p[0], float) - p[-1])) < 0.5:
                continue
            q = [np.array(e, float) for e in lagodna(p)]
            nowe = list(p)
            for kon in (0, 1):
                e, w = (q[-1], q[-1] - q[-3 if len(q) > 2 else 0]) if kon else (q[0], q[0] - q[2 if len(q) > 2 else 1])
                w = w / max(1e-9, np.hypot(*w))
                od, c = odl(e, p)
                if pr(D.wk, *e) < -0.6 or od < 0.4 or zajete(e[0], e[1], 0.8):
                    continue
                naj = None
                for kat in np.radians(np.arange(-80, 81, 10)):
                    v = np.array([w[0] * math.cos(kat) - w[1] * math.sin(kat), w[0] * math.sin(kat) + w[1] * math.cos(kat)])
                    for s in np.arange(0.5, 15, 0.5):
                        x = e + v * s
                        if pr(D.sd, *x) > -1.5 or (s > 1 and zajete(x[0], x[1], hw + 0.2)):
                            break
                        if pr(D.wk, *x) < 0:
                            koszt = s * (1 + abs(kat) * 0.35)
                            if naj is None or koszt < naj[0]:
                                naj = (koszt, e + v * (s + 1.4), s)
                            break
                if c is not None and od < 5 and (naj is None or od < naj[0] * 0.6):
                    naj = (od, c, od)
                if naj is None:
                    continue
                x = tuple(float(v) for v in naj[1])
                if naj[2] < 1.6 and len(nowe) > 2:  # brakuje odrobiny: przesuwa się sam koniec
                    nowe[-1 if kon else 0] = x
                else:
                    nowe = nowe + [x] if kon else [x] + nowe
                ile += 1
            k['al'][nr] = (hw, naw, szp, nowe)
    log('alejki dociągnięte do chodnika: %d' % ile)


def buduj(D, W, H, uw, log=print):
    """alejki, rzeczy i drzewa: D.alejki, D.drzewa, dopisuje D.plac"""
    los = random.Random(77)
    D.alejki, D.drzewa = [], []
    im = Image.new('L', (W * 2, H * 2), 0)  # alejki na rastrze co pół jednostki
    d = ImageDraw.Draw(im)
    kr = lambda x, z, r: d.ellipse(((x - r) * 2, (z - r) * 2, (x + r) * 2, (z + r) * 2), fill=1)
    for k in PARKI:
        for hw, naw, szp, p in k['al']:
            q = lagodna(p)
            D.alejki.append((hw, naw, szp, q))
            if len(q) == 1:
                kr(q[0][0], q[0][1], hw)
            for a, b in zip(q[:-1], q[1:]):
                n = max(1, int(np.hypot(*(b - a)) / 0.8))
                for t in range(n + 1):
                    c = a + (b - a) * t / n
                    kr(c[0], c[1], hw)
    A = np.array(im)
    mokro = (nd.zoom(D.sd, 2, order=1)[:H * 2, :W * 2] > -0.8) & (A > 0)
    if mokro.any():
        l, n = nd.label(mokro)
        for z, x in nd.center_of_mass(mokro, l, range(1, n + 1)):
            uw.append('alejka w wodzie: (%d, %d)' % (x / 2, z / 2))
    A[mokro] = 0
    D.aleje = A.reshape(H, 2, W, 2).sum((1, 3)) >= 2
    dal = nd.distance_transform_edt(A == 0) / 2  # odległość od alejek [jednostki]
    for k in PARKI:
        for r, x, z, w, dd, f, odm, *h in k['rz']:
            n = np.array(STR[f] if isinstance(f, str) else f, float)
            px, pz = D.siatka(x, z, w, dd, n, 0.2)
            O = D.id[(pz * D.K).astype(int), (px * D.K).astype(int)]
            wod = D.sd[pz.astype(int), px.astype(int)] > -0.5
            if r != 'POMOST' and (((O != -9500).sum() > 2) or wod.any()):
                uw.append('park: %s (%d, %d) nie mieści się (%d)' % (r, x, z, int((O != -9500).sum() + wod.sum())))
                continue
            D.plac.append(dict(k=r, x=float(x), z=float(z), w=float(w), d=float(dd), n=n, r=odm, h=h[0] if h else los.randrange(65536)))
            nr = -7000 - len(D.plac)
            u = np.array([-n[1], n[0]])
            R = [(x + u[0] * a * w / 2 + n[0] * b * dd / 2, z + u[1] * a * w / 2 + n[1] * b * dd / 2) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            q = Image.new('L', (W, H), 0) if 0 else None
            x0, x1, z0, z1 = int(min(v[0] for v in R)) - 1, int(max(v[0] for v in R)) + 2, int(min(v[1] for v in R)) - 1, int(max(v[1] for v in R)) + 2
            t = Image.new('L', ((x1 - x0) * D.K, (z1 - z0) * D.K), 0)
            ImageDraw.Draw(t).polygon([((v[0] - x0) * D.K - 0.5, (v[1] - z0) * D.K - 0.5) for v in R], fill=1)
            O = D.id[z0 * D.K:z1 * D.K, x0 * D.K:x1 * D.K]
            O[(np.array(t) > 0) & (O == -9500)] = nr
    # --- drzewa: najpierw szpalery, potem gaje i pojedyncze na trawnikach
    wol = nd.distance_transform_edt(D.id == -9500) / D.K  # odległość od urządzeń i domów
    siat = {}

    def wolno(x, z, od, om):
        i, j = int(x * 2), int(z * 2)
        if any(a < x < c and b < z < d for a, b, c, d in plan.PLAZE) and D.sd[int(z), int(x)] > -17.5:  # na piasku nic nie rośnie
            return False
        if not (2 < x < W - 3 and 2 < z < H - 3) or D.parkm[int(z), int(x)] == 0 or D.wk[int(z), int(x)] < 1.0 or D.sd[int(z), int(x)] > -1.6 or dal[j, i] < od or wol[int(z * D.K), int(x * D.K)] < om:
            return False
        for a in range(int(x // 6) - 1, int(x // 6) + 2):
            for b in range(int(z // 6) - 1, int(z // 6) + 2):
                for px, pz, pr in siat.get((a, b), ()):
                    if math.hypot(px - x, pz - z) < pr:
                        return False
        return True

    def sadz(x, z, rodz, sk, r):
        siat.setdefault((int(x // 6), int(z // 6)), []).append((x, z, r))
        D.drzewa.append((x, z, rodz, sk))
    for k in PARKI:
        for hw, naw, szp, p in k['al']:
            if not szp or len(p) < 2:
                continue
            q = lagodna(p)
            S = np.concatenate([[0], np.cumsum([np.hypot(*(b - a)) for a, b in zip(q[:-1], q[1:])])])
            n = int(S[-1] / szp)
            for i in range(n):
                s = (i + 0.5) * S[-1] / n
                j = min(len(q) - 2, int(np.searchsorted(S, s) - 1))
                a, b = q[j], q[j + 1]
                t = (s - S[j]) / max(1e-6, S[j + 1] - S[j])
                c, v = a + (b - a) * t, (b - a) / max(1e-6, np.hypot(*(b - a)))
                for st in (-1, 1):
                    x, z = c[0] - v[1] * st * (hw + 1.7), c[1] + v[0] * st * (hw + 1.7)
                    if wolno(x, z, 1.2, 0.6):
                        sadz(x, z, 0, 1.25 + 0.18 * los.random(), 4.2)
    for k in PARKI:
        for x, z, rodz, sk in k.get('drz', ()):  # skwery: drzewa wzdłuż brzegu
            if wolno(x, z, 0.75, 0.6):
                sadz(x, z, rodz, sk, 3.0)
    rs = np.random.RandomState(5)
    szum = nd.gaussian_filter(rs.randn(H, W).astype(np.float32), 9)
    szum /= szum.std()
    for nr, k in enumerate(PARKI):
        zz, xx = np.nonzero(D.parkm == nr + 1)
        ile = len(xx)
        if not ile or not k['gaj']:
            continue
        prog = np.quantile(szum[zz, xx], 1 - k['gaj'])
        for _ in range(ile // 5):
            i = los.randrange(ile)
            x, z = xx[i] + los.random(), zz[i] + los.random()
            if any(math.hypot(x - a, z - b) < r for a, b, r in k['pol']):
                continue
            wys = -D.sd[int(z), int(x)] if int(x) < W and int(z) < H else 99
            nad = 1.6 < wys < 4.5 and x < 2210
            g = szum[int(z), int(x)] > prog
            if not g and not nad and los.random() > 0.05:
                continue
            if wolno(x, z, 1.5, 0.8):
                if nad and k['wierzby']:
                    if los.random() < 0.45:
                        sadz(x, z, 3, 1.05 + 0.3 * los.random(), 5.5)
                elif g and szum[int(z), int(x)] > prog + 1.1:
                    sadz(x, z, 1, 0.95 + 0.5 * los.random(), 2.6)
                else:
                    sadz(x, z, 0, 1.15 + 0.6 * los.random(), 4.6 if g else 9.0)
    log('parki: %d, alejek %d (%.1f km), urządzeń %d, drzew %d' % (len(PARKI), len(D.alejki), sum(sum(np.hypot(*(b - a)) for a, b in zip(q[:-1], q[1:])) for _, _, _, q in D.alejki) * 0.0019, sum(len(k['rz']) for k in PARKI), len(D.drzewa)))


def rysuj(D, d):
    for hw, naw, szp, q in D.alejki:
        if len(q) == 1:
            d.ellipse((q[0][0] - hw, q[0][1] - hw, q[0][0] + hw, q[0][1] + hw), fill=(236, 226, 200))
        else:
            d.line([tuple(v) for v in q], fill=(236, 226, 200), width=max(1, int(hw * 2)))
    for x, z, r, s in D.drzewa:
        c = {0: (60, 110, 50), 1: (30, 80, 60), 3: (120, 150, 60)}[r]
        d.ellipse((x - 1.4 * s, z - 1.4 * s, x + 1.4 * s, z + 1.4 * s), fill=c)
