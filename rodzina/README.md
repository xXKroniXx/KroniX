# KroniX: Rodzina

Gra 3D z widokiem z pierwszej osoby (FPP) + **tycoon mafii**. Chicago, Illinois, 1932–1934 — prohibicja,
Wielki Kryzys, Wystawa Światowa i koniec ery gangsterów.
Własny silnik w czystym C na **OpenGL 3.3** (bez zewnętrznych bibliotek): jeden plik `.exe` na Windows i aplikacja na Maca.

**Obraz:** skany prawdziwych cegieł, betonu, drewna i tkanin, ludzie na anatomicznych siatkach z nagranym ruchem,
zmienna pogoda (słońce, mgła, ulewa, śnieg, kałuże, które schną), neony i latarnie, cienie i odbicia.
Wszystko mieści się w jednym pliku `.exe`.

**Dźwięk:** syntezator małego zespołu jazzowego (fortepian, kontrabas, trąbka z tłumikiem, saksofon,
szczotki, wibrafon, akordeon, organy) w stereo z pogłosem; tło miasta — deszcz, kolejka „L”,
klaksony, gwar w lokalach, zegar w gabinecie, syrena mgłowa w dokach.

## Jak uruchomić

1. Pobierz `KroniX_Rodzina.exe` (ten folder) na komputer z Windows.
2. Kliknij dwa razy. Jeśli Windows SmartScreen zapyta — „Więcej informacji” → „Uruchom mimo to”.
3. Zapis gry trafia do pliku `kronix_rodzina_zapis.txt` obok .exe, ustawienia do `kronix_rodzina_ustawienia.txt`.
4. Wymagana karta graficzna z OpenGL 3.3 (praktycznie każda od 2010 r.). **Jakość grafiki jest domyślnie automatyczna**:
   gra mierzy, jak radzi sobie komputer, i sama dobiera poziom, żeby było płynnie. W Opcjach możesz ustawić ją na
   stałe (Niska / Średnia / Wysoka / Ultra), zmienić pole widzenia i czułość myszy. F3 pokazuje FPS i czasy klatki.

### Mac (macOS 11 lub nowszy, Apple Silicon i Intel)
1. Pobierz `KroniX_Rodzina_Mac.zip` (ten folder) i kliknij dwa razy, żeby rozpakować.
2. Kliknij dwa razy „KroniX Rodzina”. Za pierwszym razem macOS zatrzyma niesprawdzoną aplikację: kliknij „Gotowe”, potem
   **Ustawienia systemowe → Prywatność i ochrona → Otwórz mimo to**. Pyta tylko raz.
3. Gdyby pisał, że aplikacja jest uszkodzona: w Terminalu wpisz `xattr -dr com.apple.quarantine ` (ze spacją na końcu),
   przeciągnij ikonę gry do okna i wciśnij Enter.
4. Różnice w sterowaniu: celowanie i garda także klawiszem **Option**, pełny ekran **Ctrl+Cmd+F**, wyjście **Cmd+Q**.
5. Zapisy, ustawienia i dziennik błędów (`kronix_log.txt`): `~/Library/Application Support/KroniX Rodzina`.

## Edycja na własnym komputerze (Windows)

**Pobranie wszystkich plików:** wejdź na
https://github.com/xXKroniXx/KroniX/archive/refs/heads/claude/procedural-game-levels-n7yqgj.zip
(albo na GitHubie: przełącz gałąź na `claude/procedural-game-levels-n7yqgj` → zielony przycisk
**Code** → **Download ZIP**) i rozpakuj, np. do `C:\KroniX`. Folder `rodzina` to gra, `engine` to silnik.

**Co gdzie edytować** (zwykły Notatnik wystarczy, wygodniej: Visual Studio Code):

| Co | Gdzie |
| --- | --- |
| dialogi, misje, wybory, zmienne fabuły | `rodzina/data/*.txt` (np. `20_akt1.txt`, `40_kronika.txt`) |
| sklepy, sprzedawcy, ich asortyment | `rodzina/data/46_lokale.txt` |
| domy na sprzedaż, sen | `rodzina/data/45_domy.txt` |
| losowe zdarzenia na ulicy | `rodzina/data/48_zdarzenia.txt` |
| przedmioty (ceny, leczenie), postacie mówiące | `rodzina/data/00_gra.txt` |
| mapa miasta: ulice, budynki, parki, tory | `rodzina/tools/miasto.py` |
| wnętrza, rozstawienie NPC | `rodzina/tools/maps.py` (generuje `data/10_mapy.txt`) |
| towar na półkach, meble mieszkań | `rodzina/src/goods.c`, `rodzina/src/furniture.c` |
| kod gry (C) | `rodzina/src/*.c` |
| silnik (grafika, dźwięk, kolizje) | `engine/` |

**Na Macu** wystarczy dwuklik w `build_mac.command` (za pierwszym razem poprosi o instalację narzędzi Apple).

**Zbudowanie .exe po zmianach** (jednorazowa instalacja, potem już tylko dwuklik):
1. Pobierz **w64devkit** (kompilator C, bez instalacji): https://github.com/skeeto/w64devkit/releases
   → plik `w64devkit-x64-….exe`, uruchom i rozpakuj do `C:\w64devkit`.
2. Zainstaluj **Python 3**: https://www.python.org/downloads/ — przy instalacji zaznacz
   **„Add python.exe to PATH”**.
3. Kliknij dwa razy `rodzina/build_windows.bat`. Po ok. minucie obok pojawi się nowy
   `KroniX_Rodzina.exe`. Jeśli w danych jest błąd (np. literówka w nazwie skryptu), gra przy starcie
   pokaże numer linii.

## Otwarte miasto i samochody

Całe Chicago to **jedna duża mapa** (ok. 670 × 425 m, prawie pięć razy większa niż wcześniej), bez ekranów
ładowania między dzielnicami:

* **Śródmieście (Loop)** z wieżowcami art déco, Michigan Avenue, ratusz, bank, teatr, dworzec;
* **Polonia, Mała Italia, Chinatown, Levee, North Side, Cicero, dzielnica bungalowów** — każda z inną zabudową;
* **strefa przemysłowa**: huta i gazownia South Works, rzeźnie Union Stock Yards, magazyny, bocznice kolejowe;
* **parki**: Grant Park z fontanną, Lincoln Park ze stawem, plaża i molo nad jeziorem Michigan;
* **Wzgórza Palos**: las, skały, polne drogi, leśna chata i maszt radiowy;
* **autostrada Outer Drive** — wiadukt nad rzeką i brzegiem jeziora, zjazdy do miasta;
* **nowe Chicago 5 × 5 km** (na razie w menu jako „Zwiedzaj nowe Chicago”, bez fabuły): sieć prawdziwych ulic, dzielnice, parki i jezioro,
  a nad ulicami kolej z trzema liniami i 21 stacjami. Wchodzisz schodami na peron, skład podjeżdża i otwiera drzwi, siadasz w wagonie i jedziesz;
* **kolejka „L”** na estakadzie (stara mapa fabularna): trzy linie, stacje, na które można wejść i pojechać (bilet 1 $, przejazd
  oglądasz z wagonu, **E** przewija).

* **Plan miasta (M)** — mapa z nazwami ulic, stacjami i celem; kliknięcie stawia własny znacznik.
* **Ruch uliczny** — auta jeżdżą po ulicach zgodnie z sygnalizacją, piesi chodzą chodnikami i przechodzą tylko po pasach.
* **Dwadzieścia modeli aut** — od taniego Bolta po Celeste Speedster, a do tego kombi, karawan, ambulans i ciężarówki robocze.
  Każdy ma własny silnik, dźwięk, wnętrze i zegary.
* **Znacznik celu** — złoty słup światła, punkt na minimapie i odległość w metrach.
* **Samochody** — podejdź do auta i naciśnij **E**. W/S — gaz/hamulec/wsteczny, A/D — skręt,
  Spacja — hamulec ręczny, LPM — klakson, C — kamera z kabiny albo zza auta, Shift — tryb Eko (przepisowo) albo Sport (bez limitu), mysz — rozglądanie, E (po zatrzymaniu) — wysiądź.
* **Maska, bagażnik, drzwi** — podejdź do przodu, tyłu albo boku auta i naciśnij **E**. Pod maską jest silnik do naprawy
  (minigra; ze skrzynką narzędziową naprawisz prawie wszystko), w bagażniku schowasz pieniądze, broń i towar.
* **Zniszczenia** — karoseria się gnie, części odpadają, silnik dymi i słabnie, opony łapią gumę.
* **Zegary na kokpicie** — prędkość, paliwo, temperatura i olej czytasz z deski rozdzielczej. Zepsuty silnik poznasz po dymie i wariujących wskazówkach.
* **Paliwo i stacje** — **E** przy dystrybutorze bierze pistolet, **E** przy klapce wlewu go wkłada, przytrzymany **LPM** leje,
  **E** wyjmuje i odwiesza. **R** przy dystrybutorze napełnia kanister.
* **Kradzież** — zamek wytrychem (**E**), wybita szyba (**R**), odpalanie na kable; kierowcę możesz wziąć na muszkę
  (**PPM**): wysiądzie z rękami w górze albo doda gazu.

## Pogoda i woda

* **Deszcz** — woda spływa do rynsztoków i kolein, pod markizą i wiaduktem jest sucho, mokry asfalt odbija światła. W kałuży auto traci przyczepność.
* **Rzeka i jezioro** — prawdziwa głębokość, fale, przybój, łodzie i kaczki. Skacz z nabrzeża, płyń, wyjdź na plażę albo po drabince (**E**).
  Zimna woda odbiera siły: w październiku masz około półtorej minuty.
* **Auto w wodzie** — chwilę pływa, nabiera wody i tonie. Wysiądź (**E**), zanim zejdzie na dno. Kupione auto wyłowi dźwig i odstawi do garażu, do naprawy.
* **Policja na brzegu** — nie wskoczy za tobą, ale poczeka. Pod murem nabrzeża i pod mostem cię nie widzi.

## Życie miasta

* **1200 mieszkańców** ma dom, pracę i plan dnia. W nocy ulice pustoszeją, rano ludzie idą do pracy.
* **Każdy budynek ma wnętrze**: klatki schodowe z mieszkaniami, biura, hale, hotel, kino, dwadzieścia sklepów i lokali.
  **E** — pukanie albo wejście, **R** — wytrych, przytrzymane **R** — łom (szybko i głośno). Mieszkania innych ludzi są zamknięte;
  możesz się włamać i je okraść, ale sąsiedzi słyszą. Drzwi otwierają się naprawdę: widać przez nie wnętrze i wchodzi się bez ekranu ładowania.
* **Własne mieszkania** — kupno, wynajem, schowek, sen do wybranej godziny.

### Ranni i świadkowie strzelanin
Kto dostanie kulę, najpierw przewraca się jak prawdziwe ciało, a potem decyduje miejsce trafienia:
* **głowa** – koniec, niczego się już nie dowiesz,
* **tułów** – może przeżyć; leży albo siedzi i jęczy, z czasem słabnie,
* **ręka, noga, pięści** – prawie zawsze przeżywa.
Do rannego podchodzisz i wciskasz `E`. Możesz go wypytać, opatrzyć bandażem (wstaje i odchodzi, kulejąc), zabrać mu portfel albo go zostawić.
Drugi strzał kończy sprawę. W misjach ważni przeciwnicy też tak działają: strzał w głowę zamyka trop, a gra podsuwa wtedy słabszą poszlakę.
Nikt nie pojawia się i nie znika na oczach gracza: ludzie przychodzą zza rogu albo z bramy i tak samo odchodzą.

### Twarze i zachowanie
Ludzie mają mimikę: złoszczą się, boją, śmieją, krzywią z bólu, a usta poruszają się zgodnie z tym, co mówią. Słuchacz reaguje na słowa.
Przechodnie są prawdziwą przeszkodą. Gdy w kogoś wbiegniesz, zatoczy się, odwróci i powie, co o tym myśli, a czasem wyląduje na chodniku.
Ubrania szyje program (`tools/people/tailor.py`, tkanina: `engine/tools/cloth`), a wszystkie postacie przelicza `python3 tools/people/people.py` (ok. 3–4 minut).

### Scenki uliczne
Miasto gra samo. Co minutę lub dwie przechodnie w pobliżu odgrywają krótką scenkę: złodziej wyrywa kobiecie torebkę, wiatr porywa kapelusz,
narzeczeni się kłócą, ktoś ucieka z restauracji bez płacenia, pijak kłania się latarni. Każdy ruch jest animowany, a gapie stają i patrzą.
* **Uciekiniera można złapać**: dobiegnij i wciśnij `E` (powalenie), uderz go pięścią albo weź na muszkę. Upuszcza wtedy łup.
* **Rzecz z chodnika** podnosisz przez `E`. Właściciel ją odbierze i podziękuje, a jeśli odejdziesz, zostaje u ciebie i ludzie to zapamiętają.
* Możesz też nic nie robić. Czasem złodzieja goni dzielnicowy, czasem ofiara zostaje z niczym.
* Nowe scenki dopisuje się w `data/50_scenki.txt`, bez ruszania kodu. Opis słów jest na górze pliku i w `src/scenki.c`.

## Fabuła

Październik 1932. **Vincenzo Vitale**, mechanik okrętowy i syn zegarmistrza, po trzech latach wraca do Chicago.
Jego ojciec Ettore zniknął w marcu 1929 razem z osiemdziesięcioma tysiącami dolarów Dona Salvatore Marino, a po
sześciu dniach wyłowiono go z rzeki. Całe miasto uznało go za złodzieja. Został po nim srebrny zegarek zatrzymany
na 3:33 — i Vincenzo postanawia sprawdzić, dlaczego.

Pięć aktów: **Syn zegarmistrza**, **Rodzina**, **Wojna**, **Miasto** i **Trzecia trzydzieści trzy**. Dwa ostatnie
toczą się już w czasie, gdy prowadzisz Rodzinę (Księga). Po drodze śledzenie auta, skradanie się po archiwum
komendy, otwieranie sejfu ze słuchu, pościgi, nocny transport w dokach, atak na browar i wybory, które
zmieniają zaufanie Dona, stosunki z rodzinami i zakończenie.

**Zdarzenia na ulicy** — między misjami miasto samo cię zaczepia: ktoś woła, dzwoni, ucieka albo prosi o pomoc.
Możesz podejść albo iść dalej.

## Tycoon: Księga Rodziny (`K`)

Po przejęciu rodziny gra zamienia się w strategię — dzień po dniu (`N` kończy dzień):

* **Miasto** — 8 dzielnic Chicago, wpływy każdej rodziny, ochrona dzielnic, dojazd do dzielnic w 3D.
* **Biznesy** — meliny, kasyna, bukmacherzy, kluby jazzowe, browary, bimbrownie, port przemytniczy,
  pralnie pieniędzy, restauracje, lombardy, hale bokserskie. Rozbudowa do 3 poziomów, zarządcy.
  Łańcuch alkoholu: browary produkują beczki, meliny i kluby je zużywają.
* **Ludzie** — rekruci z cechami (walka, spryt, lojalność), poziomy, awans na capo, pensje,
  strażnicy dzielnic, zarządcy lokali, żołnierze. Nielojalni ludzie dezerterują albo sypią policji.
* **Akcje** — haracz, przemyt, napady (ciężarówka, pociąg, bank), sabotaż, atak na dzielnicę,
  łapówki, zamach na bossa, werbunek. Wysyłasz ekipę albo **prowadzisz akcję osobiście w 3D**.
* **Rodziny** — Russo, Irlandczycy, Triada i Syndykat Kane'a mają własną AI: zarabiają, werbują,
  atakują ciebie i siebie nawzajem. Dyplomacja: prezenty, rozejm, sojusz, trybut (lennik),
  przyłączenie rodziny, wojna.
* **Policja i FBI** — gorączka rośnie z każdą akcją; naloty, aresztowania, a przy wysokiej
  gorączce federalne śledztwo podatkowe (jak u Capone). 100% śledztwa = przegrana.
* Losowe wydarzenia z wyborami: kapitan policji, dziennikarz, szczur, wesele u rywala, wybory radnego,
  transport z Kanady… i **koniec prohibicji 5 grudnia 1933**, który zmienia ekonomię.

### Kronika (czerwiec 1933 – 1934)

Okres Księgi to nie tylko liczby. W wyznaczone dni ktoś puka do drzwi — i scena rozgrywa się w 3D:

* **agent Kessler** z wydziału podatkowego Departamentu Skarbu (ten od Capone) przychodzi do trattorii,
* wieczór z Lucią w klubie jazzowym **Blue Moon** na Rush Street,
* niedzielny obiad u matki w Polonii,
* Bronek, przyjaciel z dzieciństwa, chce zostać capo — a potem okazuje się, co federalni mają na jego brata,
* **zamach** na trattorię podczas kolacji,
* lądowanie eskadry Balbo na jeziorze Michigan i festa na Taylor Street,
* Victor Kane, wybory radnych i kontrakt na **Wystawie Światowej**,
* herbata z Lee Wongiem i propozycja nie do odrzucenia (opium),
* przeszukanie federalnych, Lucia w kościele św. Rocha, pijany Nico… i noc końca prohibicji.

Wybory zmieniają Księgę (szacunek, gorączka, śledztwo, sojusze, wojny) i **zakończenie** (m.in. KOMISJA,
CAPO DI TUTTI CAPI, KALIFORNIA). Co tydzień przychodzi **Chicago Daily Herald** z prawdziwymi nagłówkami
z 1933 roku i wiadomościami o twojej Rodzinie.

**Wizyty w lokalach:** w zakładce Biznesy wybierz lokal → „Odwiedź lokal”. Wchodzisz do klubu jazzowego
(zespół na scenie, tancerze), meliny za zakładem fryzjerskim, kasyna z ruletką, biura bukmachera albo hali
bokserskiej. Kierownik zawsze ma sprawę do załatwienia: dziennikarz, szuler, radny z długami, ustawiona
walka, awanturnik z North Side…

Wygrywasz, gdy każda rodzina jest rozbita, przyłączona, jest twoim lennikiem albo sojusznikiem,
a ty kontrolujesz co najmniej 5 dzielnic. Zakończenie zależy od tego, czy zdobyłeś miasto siłą, czy słowem.

## Policja, salon i warsztat

* **Drobne wykroczenia** — przekroczenie prędkości (znak limitu wisi przy prędkościomierzu), stłuczka: zjedź na bok
  i zatrzymaj się, dostaniesz mandat. Odjazd zamienia mandat w pościg.
* **Poważniejsze przestępstwa** — gdy ktoś widzi, dzwoni na komendę i pojawiają się gwiazdki (1–5). Policjanci wysiadają, biegną za tobą,
  łapią za kołnierz (**LPM** — wyrwij się), wyciągają z auta, skuwają i wiozą na komendę. Od trzech gwiazdek stawiają blokady
  i strzelają w powietrze, od czterech po nogach. Naprawdę otwierają ogień dopiero, gdy ty zaczniesz strzelać.
* **Ręce do góry** — **N** podczas pościgu: łagodniejszy wyrok i nikt nie strzela.
* **Kontrola drogowa** — pierwsze **E** tylko ostrzega, drugie to ucieczka z auta. Bagażnik też mogą przeszukać.
* **Ucieczka** — zniknij im z oczu (pasek pod gwiazdkami). Skręcaj ostro: radiowozy czasem przestrzeliwują zakręt, tym rzadziej,
  im więcej gwiazdek. Pomaga też budynek, kolejka „L”, zmiana auta i świeży lakier w warsztacie.
* **Zatrzymanie** — sąd skazuje za to, co da się udowodnić. W konwoju na komendę Rodzina może cię odbić: szansa rośnie
  z szacunkiem, liczbą ludzi i rozwojem organizacji. Inaczej odsiadka (Spacja przewija resztę wyroku). Ranny trafiasz do szpitala.
* **Salon Harding Motors** (Michigan Avenue) — czternaście modeli od $190 do $3900, osiem lakierów. Własne auto nie ściąga policji
  i czeka tam, gdzie je zostawisz (zielony znacznik na minimapie i planie).
* **Warsztat u Ottona** (Cermak Road) — naprawa, lakierowanie, laweta, sprzedaż oraz nowe papiery dla kradzionego auta,
  które zostawisz pod bramą. Garaż mieści sześć aut.
* **Szpital św. Łukasza** i **Komenda Policji** — też mają wnętrza; u sierżanta da się „załatwić” zmniejszenie Gorączki.

## Sterowanie

| Klawisz | Akcja |
|---|---|
| W A S D | ruch (A/D — krok w bok) |
| mysz / ← → | rozglądanie się / obrót |
| LPM | strzał (Thompson — przytrzymaj); bez broni cios |
| PPM | celowanie; bez broni garda |
| Ctrl / C | kucanie (ciszej, chowasz się za biurkami) |
| R | przeładowanie; przy drzwiach wytrych, przytrzymane: łom; w aucie: postaw auto z powrotem na jezdni |
| 1–4, kółko myszy, Q | zmiana broni |
| C w aucie | kamera z kabiny albo zza auta |
| E / Enter | rozmowa, drzwi, wybór, wsiadanie do auta |
| Spacja | skok; w aucie hamulec ręczny |
| M | plan miasta |
| H | szybkie leczenie |
| Shift | bieg; w aucie tryb jazdy: Eko (trzyma limit ulicy) albo Sport (bez limitu) |
| Tab | Ekwipunek (walizka: broń i przedmioty) |
| K | Księga Rodziny (po przejęciu rodziny) |
| N | koniec dnia (w Księdze); podczas pościgu ręce do góry |
| Esc | menu / wstecz; przytrzymane w scenie: pomiń |
| F3 | FPS i czasy klatki |
| F11 / Alt+Enter | pełny ekran |

Pad Xbox: lewa gałka — ruch, prawa — rozglądanie, RT — strzał, LT — kucanie, A — akcja, B — wstecz, X — przeładowanie.

## Budowanie (Linux)

```sh
./build.sh          # build/kronix_test (Linux, testy) + KroniX_Rodzina.exe (mingw-w64)
./build.sh mac      # KroniX_Rodzina_Mac.zip: na Macu clang, gdzie indziej zig cc (pip install ziglang albo ZIG=…; podpis: RCODESIGN=…)
./build.sh atrapa   # build/kronix_mac_atrapa: warstwa macOS sprawdzana na Linuksie (scenariusz w KX_ATRAPA)
sh tests/run.sh     # walidacja fabuły, obie ścieżki prologu, symulacja tycoona
python3 tools/maps.py   # regeneracja data/10_mapy.txt
# silnik: ../engine (README tam), przykład: ../engine/examples/demo
./build/kronix_test --simtycoon 200   # symulacja 200 dni imperium z prostą AI gracza
```

Struktura: `src/human.c`, `src/ruch.c` (postacie i animacje), `src/city.c`, `src/town_*.c` (miasto i wnętrza), `src/vehicle.c`,
`src/auta_akcje.c` (auta, maska, bagażnik), `src/patrol.c` (policjanci), `src/woda.c`, `src/plywanie.c` (woda), `src/world3d.c` (ruch, kolizje, NPC), `src/combat.c` (walka), `src/law.c`
(policja), `src/tycoon.c` (Księga), `src/script.c` (język fabuły), `src/ui.c` (menu i HUD), `data/*.txt` (fabuła i mapy),
`assets/` (skany, siatki, ruch), `tools/` (generatory). Renderer, dźwięk, fizyka i animacja są w `../engine`.

Testy z obrazem (Linux, OSMesa): `./build/kronix_test --render --script plik.txt` — polecenie `shot x.bmp`
zapisuje zrzut ekranu; `--wav utwór 30 x.wav` renderuje muzykę do pliku, a `KX_WAV=x.wav` cały dźwięk z testu.
Wykrywacz skoków animacji: `debug animqa` + `KX_ANIMDBG=1`; kontrola klipów: `python3 tools/people/sprawdz.py`.
Przegląd stawów: `debug stawy` (każdy klip, rzecz i broń na pięciu budowach ciała: nadgarstki, łokcie, palce, rozciąganie skóry; idzie też w
`tests/run.sh`), `debug stawy 1` … `debug stawy 0` mierzy to samo na żywo. Kości i skórę dłoni liczą `tools/people/kosci.py` i `skora.py`, chwyty broni i
kierownicy `chwyt.py` (→ `src/chwyty.h`). Inne przełączniki: `engine/README.md`.

Pomiar wydajności: `KX_BENCH=1 ./build/kronix_test --render --script plik.txt` z poleceniem `bench NAZWA KLATKI`.

## Źródła i licencje

* Skany powierzchni: **Poly Haven** (polyhaven.com), CC0. Siatki i skóra postaci: zasoby **MakeHuman**, CC0.
* Nagrania ruchu: *The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with
  funding from NSF EIA-0196217.*
* `engine/third_party`: stb_image (domena publiczna / MIT). Czcionki w `engine/tools/fonts`: SIL Open Font License.
