"""Wystrój kabin: jedno źródło dla karoserii (auta.py: fotele, deska, podsufitka), kokpitów (kokpit.py: zegary, konsola, drzwi) i gry (src/auta_dane.h: barwy, tarcze, kierownica).
Każdy model ma wnętrze na miarę swojej klasy: roboczy ma gołą blachę i jeden zestaw zegarów, tani trzy zegary i kratę na siedzeniu, sportowy obrotomierz i kubły, luksusowy orzech, mosiądz i pikowaną skórę."""
LAK, BLO, CHR, SZY, GUM, CIE, WNE, KOS, BAK, DRE, GIL, MOS, SZK, CZE, TAP, PAP = range(16)
SKO, SUK, TWE, JOD, LIN, AKS, DRZ, EMA = 'L_LEATHER_PALE', 'L_CLOTH', 'L_TWEED', 'L_HERRINGBONE', 'L_LINEN', 'L_CLOTH', 'L_WOOD', 'L_CARPAINT'
JAS = 'L_WOOD_LIGHT'
# rodzaje zegarów (jak ZG_* w src/kokpit.c)
MPH, PAL, WOD, OLE, AMP, OBR, LUK, GOD = range(8)
# obudowa na desce: kształt (pół szerokości, pół wysokości, wykładniki obrysu) i zegary (rodzaj, z, y, promień); 'tuby' = osobne puszki; 'kons' = małe zegary w konsoli
UKLAD = {
    'owal': dict(o=(0.0825, 0.0420, 0.50, 0.58), zeg=((MPH, 0.0, 0.001, 0.0300), (PAL, -0.0535, 0.0190, 0.0168), (WOD, -0.0535, -0.0172, 0.0168), (OLE, 0.0535, 0.0190, 0.0168), (AMP, 0.0535, -0.0172, 0.0168))),
    'blacha': dict(o=(0.0740, 0.0415, 0.20, 0.20), zeg=((MPH, -0.0345, 0.0010, 0.0315), (PAL, 0.0190, 0.0182, 0.0148), (AMP, 0.0528, 0.0182, 0.0148), (WOD, 0.0190, -0.0160, 0.0148), (OLE, 0.0528, -0.0160, 0.0148))),
    'trojka': dict(o=(0.0720, 0.0350, 0.85, 0.80), zeg=((MPH, 0.0, 0.001, 0.0275), (PAL, -0.0470, 0.0, 0.0145), (AMP, 0.0470, 0.0, 0.0145))),
    'rzad': dict(o=(0.0880, 0.0310, 0.30, 0.45), zeg=((MPH, 0.0, 0.0, 0.0262), (PAL, -0.0690, 0.0, 0.0132), (WOD, -0.0408, 0.0, 0.0132), (OLE, 0.0408, 0.0, 0.0132), (AMP, 0.0690, 0.0, 0.0132))),
    'wachlarz': dict(o=(0.0870, 0.0400, 0.0, 0.0), zeg=((LUK, 0.0, -0.0215, 0.0500), (PAL, -0.0700, 0.0040, 0.0130), (WOD, -0.0660, -0.0225, 0.0130), (OLE, 0.0700, 0.0040, 0.0130), (AMP, 0.0660, -0.0225, 0.0130))),
    'duet': dict(tuby=1, zeg=((MPH, -0.0365, 0.0, 0.0305), (OBR, 0.0365, 0.0, 0.0305)), kons=(PAL, WOD, OLE, AMP)),
    'solo': dict(tuby=1, zeg=((MPH, 0.0, 0.0, 0.0365),), kons=(PAL, WOD, OLE, AMP)),
    'wyscig': dict(tuby=1, zeg=((OBR, 0.0, 0.002, 0.0335), (MPH, -0.0600, -0.0060, 0.0190), (WOD, 0.0600, -0.0060, 0.0190)), kons=(PAL, OLE, AMP)),
}
# tarcze: 0 kremowe, 1 czarne, 2 srebrne, 3 kość słoniowa ze złotem; marka: wiersz emblematów; kier: model kierownicy i barwa wieńca
# deska: materiał półki w karoserii; pas: przód deski; lico: tło zegarów; ramki: obrączki; kon: konsola; drzwi, siedz, podloga, ramy (listwy okien); skora/sukno/drewno: barwa i materiał
W = {
    'SEDAN': dict(uk='owal', tarcze=0, marka=0, kier=('BANJO', 0x16110E), deska=DRE, pas=DRE, lico=DRE, kon='zwykla', kmat=BLO, gal=KOS, drzwi='sukno', siedz='plisy', ramy=DRE, skora=(0x9A8464, TWE), sukno=(0xA89878, SUK), drewno=(0xB0A498, DRZ), dod=('medal',)),
    'COUPE': dict(uk='rzad', tarcze=2, marka=1, kier=('BANJO', 0x3A1A0E), deska=DRE, pas=DRE, lico=GIL, kon='deco', kmat=CHR, gal=BLO, drzwi='pik', siedz='kubly', ramy=DRE, skora=(0x7E1F1A, SKO), sukno=(0xC8B898, SUK), drewno=(0x6E5C54, DRZ), dod=('radio', 'zapalniczka')),
    'ROADSTER': dict(uk='duet', tarcze=2, marka=2, kier=('SPORT', 0x5E3418), deska=WNE, pas=GIL, lico=GIL, kon='sport', kmat=GIL, gal=KOS, drzwi='sport', siedz='kubly', ramy=CHR, skora=(0x9A5E2C, SKO), sukno=(0xB89868, SUK), drewno=(0xB07040, DRZ), dod=('uchwyt',)),
    'LIMO': dict(uk='wachlarz', tarcze=3, marka=3, kier=('LUKS', 0xC8B68E), deska=DRE, pas=DRE, lico=DRE, ramki=MOS, kon='luks', kmat=DRE, gal=KOS, drzwi='luks', siedz='pik', tyl=TAP, podloga='dywan', ramy=DRE, skora=(0x231D1A, SKO), sukno=(0xCDBFA2, SUK), drewno=(0xC4AC90, DRZ), dod=('radio', 'uchwyt', 'przegroda', 'firanki', 'wazonik')),
    'TAXI': dict(uk='trojka', tarcze=1, marka=4, kier=('PROSTA', 0x121212), deska=BLO, pas=BLO, lico=BLO, kon='zwykla', kmat=BLO, gal=BAK, drzwi='derma', siedz='gladka', ramy=BLO, skora=(0x3E1C16, SKO), sukno=(0x7A6A52, SUK), drewno=(0xD8B8A0, DRZ), dod=('taks', 'medal', 'licencja', 'porecz')),
    'POLICE': dict(uk='solo', tarcze=1, marka=0, kier=('PROSTA', 0x141414), deska=BLO, pas=BLO, lico=BLO, ramki=CHR, kon='sport', kmat=BLO, gal=BAK, drzwi='derma', siedz='gladka', ramy=BLO, skora=(0x211E1C, SKO), sukno=(0x6A6C70, SUK), drewno=(0xD8B8A0, DRZ), dod=('odbiornik', 'syrena', 'poszukiwany')),
    'VAN': dict(uk='blacha', tarcze=1, marka=5, kier=('CIEZ', 0x181716), deska=LAK, pas=LAK, lico=BLO, ramki=BLO, kon='blacha', kmat=BLO, gal=BAK, drzwi='blacha', siedz='gladka', sciany=LAK, ramy=BLO, skora=(0xA89C78, LIN), sukno=(0x8C8468, LIN), drewno=(0xC0A080, DRZ), podloga='deski', dod=('przewozowy',)),
    'PICKUP': dict(uk='trojka', tarcze=0, marka=5, kier=('PROSTA', 0x201A16), deska=LAK, pas=LAK, lico=BLO, kon='blacha', kmat=BLO, gal=BAK, drzwi='blacha', siedz='gladka', sciany=LAK, ramy=BLO, skora=(0x5E4026, SKO), sukno=(0x8C7C5C, SUK), drewno=(0xC0A080, DRZ), dod=('medal', 'zdjecie')),
    'TRUCK': dict(uk='blacha', tarcze=1, marka=5, kier=('CIEZ', 0x121212), deska=LAK, pas=LAK, lico=BLO, ramki=BLO, kon='blacha', kmat=BLO, gal=BAK, drzwi='blacha', siedz='lawka', sciany=LAK, ramy=BLO, skora=(0x2A2420, SKO), sukno=(0x807860, LIN), drewno=(0xB89878, DRZ), podloga='deski', dod=('przewozowy',)),
    'COAL': dict(uk='trojka', tarcze=1, marka=5, kier=('STARA', 0x4A2C18), deska=DRE, pas=DRE, lico=BLO, ramki=MOS, kon='bieda', kmat=BLO, gal=BAK, drzwi='blacha', siedz='lawka', sciany=LAK, ramy=DRE, skora=(0x6A7052, LIN), sukno=(0x6A6450, LIN), drewno=(0x948A7C, DRZ), podloga='deski', dod=('zdjecie',)),
    'TUDOR': dict(uk='trojka', tarcze=0, marka=0, kier=('STARA', 0x34160E), deska=LAK, pas=LAK, lico=CHR, kon='bieda', kmat=CHR, gal=BAK, drzwi='tania', siedz='gladka', ramy=BLO, skora=(0x8E6A48, JOD), sukno=(0x94846A, SUK), drewno=(0xA88868, DRZ), dod=('medal', 'zdjecie')),
    'KOMBI': dict(uk='owal', tarcze=1, marka=0, kier=('PROSTA', 0x33200F), deska=DRE, pas=DRE, lico=DRE, kon='zwykla', kmat=DRE, gal=KOS, drzwi='drewno', siedz='gladka', ramy=DRE, skora=(0x8C6636, SKO), sukno=(0xD2C09A, LIN), drewno=(0xF0E4D0, JAS), podloga='deski', dod=('mapa', 'medal')),
    'OPLYW': dict(uk='wachlarz', tarcze=2, marka=1, kier=('DECO', 0xBCB094), deska=LAK, pas=LAK, lico=CHR, kon='deco', kmat=CHR, gal=KOS, drzwi='deco', siedz='plisy', podloga='dywan', ramy=CHR, skora=(0x7A90A8, AKS), sukno=(0xB4BAC0, SUK), drewno=(0xC09878, DRZ), dod=('radio', 'smugi', 'zapalniczka')),
    'SPEEDSTER': dict(uk='duet', tarcze=1, marka=2, kier=('SPORT', 0x141210), deska=WNE, pas=LAK, lico=GIL, kon='sport', kmat=GIL, gal=BLO, drzwi='sport', siedz='kubly', ramy=CHR, skora=(0x8E1D16, SKO), sukno=(0x8A2420, SUK), drewno=(0xB07040, DRZ), dod=('uchwyt', 'smugi')),
    'WYSCIG': dict(uk='wyscig', tarcze=2, marka=0, kier=('SZNUR', 0x9A7C4C), deska=BLO, pas=GIL, lico=GIL, ramki=MOS, kon='sport', kmat=GIL, gal=BAK, drzwi=None, siedz='kubly', ramy=BLO, skora=(0x54301A, SKO), sukno=(0x8C7C5C, SUK), drewno=(0xB07040, DRZ), podloga='blacha', dod=('gasnica',)),
    'PHAETON': dict(uk='rzad', tarcze=3, marka=3, kier=('LUKS', 0x3E1A10), deska=DRE, pas=DRE, lico=DRE, ramki=MOS, kon='luks', kmat=CHR, gal=KOS, drzwi='luks', siedz='pik', podloga='dywan', ramy=CHR, skora=(0xC9AE80, SKO), sukno=(0xC8B48C, SUK), drewno=(0x8E6052, DRZ), dod=('radio', 'uchwyt')),
    'KARAWAN': dict(uk='rzad', tarcze=3, marka=3, kier=('BANJO', 0x0E0E10), deska=DRE, pas=DRE, lico=BLO, kon='luks', kmat=BLO, gal=BLO, drzwi='sukno', siedz='plisy', podloga='dywan', ramy=DRE, skora=(0x342A34, AKS), sukno=(0x544A52, SUK), drewno=(0x4C423E, DRZ), dod=('krzyz',)),
    'AMBULANS': dict(uk='blacha', tarcze=1, marka=3, kier=('PROSTA', 0x20201E), deska=LAK, pas=LAK, lico=CHR, kon='blacha', kmat=CHR, gal=BLO, drzwi='tania', siedz='gladka', ramy=CHR, skora=(0x3C4A40, SKO), sukno=(0xE2E0D8, EMA), drewno=(0xD8C8B0, DRZ), dod=('syrena', 'apteczka')),
}
W['BOXTRUCK'] = dict(W['TRUCK'], kier=('CIEZ', 0x181716), skora=(0x4C301C, SKO)); W['TANKER'] = dict(W['COAL'], kier=('CIEZ', 0x1A1816), skora=(0x2E2A26, SKO), drewno=(0x7A7064, DRZ))
D_OF = {'BOXTRUCK': 'TRUCK', 'TANKER': 'COAL'}  # kto pożycza siatkę kokpitu
# napisy: numery jak TB_* w src/kokpit.c; dalej marki 100+, skale odbiorników 120+, papiery 140+, cyfry taksometru 160
LIGHTS, CHOKE, THROTTLE, HEATER, START, OFFON, WIPER, DIM, FARE, SIREN, MAGNETO, PUMP = range(12)
MARKA, RADIO, PAPIER, TAKS = 100, 120, 140, 160
LICENCJA, PRZEWOZ, ZDJECIE, MAPA, LISTG, OBRAZEK = range(6)
