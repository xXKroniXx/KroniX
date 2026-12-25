# KroniX: Rodzina

Gra 3D z widokiem z pierwszej osoby (FPP) + **tycoon mafii**. Chicago, Illinois, 1932–1934 — prohibicja,
Wielki Kryzys, Wystawa Światowa i koniec ery gangsterów.
Własny silnik w czystym C na **OpenGL 3.3** (bez zewnętrznych bibliotek), jeden plik `.exe` na Windows.

**Styl:** gładki low-poly 3D jak w niezależnych grach o budowaniu biznesu — noc, deszcz, mokry asfalt,
neony, światło latarni, HDR z poświatą (bloom), wygładzanie krawędzi (MSAA), mgła i ziarno filmu.
Wszystkie tekstury, modele, postacie i muzyka są generowane proceduralnie przy starcie.

**Dźwięk:** syntezator małego zespołu jazzowego (fortepian, kontrabas, trąbka z tłumikiem, saksofon,
szczotki, wibrafon, akordeon, organy) w stereo z pogłosem; tło miasta — deszcz, kolejka „L”,
klaksony, gwar w lokalach, zegar w gabinecie, syrena mgłowa w dokach.

## Jak uruchomić

1. Pobierz `KroniX_Rodzina.exe` (ten folder) na komputer z Windows.
2. Kliknij dwa razy. Jeśli Windows SmartScreen zapyta — „Więcej informacji” → „Uruchom mimo to”.
3. Zapis gry trafia do pliku `kronix_rodzina_zapis.txt` obok .exe, ustawienia do `kronix_rodzina_ustawienia.txt`.
4. Wymagana karta graficzna z OpenGL 3.3 (praktycznie każda od 2010 r.). Jakość grafiki
   (Niska / Średnia / Wysoka / Ultra), pole widzenia i czułość myszy zmienisz w Opcjach.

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
* **kolejka „L”** na estakadzie: trzy linie, stacje, na które można wejść i pojechać (bilet 1 $, przejazd
  oglądasz z wagonu, **E** przewija).

* **Plan miasta (M)** — mapa z nazwami ulic, stacjami i celem; kliknięcie stawia własny znacznik.
* **Ruch uliczny** — auta jeżdżą po ulicach zgodnie z sygnalizacją, piesi czekają na światło przy pasach.
* **Znacznik celu** — złoty słup światła, punkt na minimapie i odległość w metrach.
* **Samochody** — podejdź do auta i naciśnij **E**. W/S — gaz/hamulec/wsteczny, A/D — skręt,
  Spacja — hamulec ręczny, LPM — klakson, mysz — rozglądanie, E (po zatrzymaniu) — wysiądź. Na Racine Street przy trattorii
  stoi Packard Rodziny. Po arteriach jeździ ruch uliczny; auto z ulicy też można „pożyczyć”, ale to kradzież.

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

* **Policja** — kradzież auta, napad na kierowcę, potrącenie czy strzelanina to przestępstwa. Gdy ktoś to widzi,
  dzwoni na komendę i pod minimapą pojawiają się gwiazdki (1–5). Radiowozy na sygnale jadą po ulicach do miejsca,
  gdzie cię ostatnio widziano, wyprzedzają i zajeżdżają drogę, a kierowcy zjeżdżają im z drogi. Policjanci
  wysiadają i cię zatrzymują; od trzech gwiazdek strzelają.
* **Ucieczka** — zniknij im z oczu (pasek pod gwiazdkami pokazuje, ile jeszcze będą szukać). W budynku i w kolejce
  „L” szybciej dają spokój, a świeży lakier w warsztacie kończy pościg od razu.
* **Zatrzymanie** — łapówka albo noc w celi: grzywna, połowa amunicji i utrata kradzionego auta. Ranny trafiasz do szpitala.
* **Salon Harding Motors** (Michigan Avenue) — sześć modeli od $450 do $2600, osiem lakierów. Własne auto nie ściąga policji
  i czeka tam, gdzie je zostawisz (zielony znacznik na minimapie i planie).
* **Warsztat u Ottona** (Cermak Road) — naprawa, lakierowanie, laweta, sprzedaż oraz nowe papiery dla kradzionego auta,
  które zostawisz pod bramą. Garaż mieści sześć aut.
* **Szpital św. Łukasza** i **Komenda Policji** — też mają wnętrza; u sierżanta da się „załatwić” zmniejszenie Gorączki.

## Sterowanie

| Klawisz | Akcja |
|---|---|
| W A S D | ruch (A/D — krok w bok) |
| mysz / ← → | rozglądanie się / obrót |
| LPM | strzał (Thompson — przytrzymaj) |
| Ctrl / C | kucanie (ciszej, chowasz się za biurkami) |
| R | przeładowanie; w aucie: postaw auto z powrotem na jezdni |
| 1–4, kółko myszy, Q | zmiana broni |
| E / Enter | rozmowa, drzwi, wybór, wsiadanie do auta |
| Spacja | skok; w aucie hamulec ręczny |
| M | plan miasta |
| H | szybkie leczenie |
| Shift | bieg |
| Tab | Ekwipunek (walizka: broń i przedmioty) |
| K | Księga Rodziny (po przejęciu rodziny) |
| N | koniec dnia (w Księdze) |
| Esc / PPM | menu / wstecz |
| F11 / Alt+Enter | pełny ekran |

Pad Xbox: lewa gałka — ruch, prawa — rozglądanie, RT — strzał, LT — kucanie, A — akcja, B — wstecz, X — przeładowanie.

## Budowanie (Linux)

```sh
./build.sh          # build/kronix_test (Linux, testy) + KroniX_Rodzina.exe (mingw-w64)
sh tests/run.sh     # walidacja fabuły, obie ścieżki prologu, symulacja tycoona
python3 tools/maps.py   # regeneracja data/10_mapy.txt
# silnik: ../engine (README tam), przykład: ../engine/examples/demo
./build/kronix_test --simtycoon 200   # symulacja 200 dni imperium z prostą AI gracza
```

Struktura: `src/render.c` (OpenGL: oświetlenie, HDR, bloom, deszcz), `src/glapi.*` (własny loader GL),
`src/tex.c` (proceduralne tekstury), `src/models.c` (rekwizyty), `src/human.c` (postacie ze szkieletem),
`src/city.c` (mapy → miasto 3D: fasady, witryny, neony, wnętrza), `src/ui2d.c` (UI z czcionkami SDF),
`src/audio.c` (syntezator jazzowy, efekty, ambient), `src/world3d.c` (ruch, kolizje, NPC),
`src/combat.c` (FPS, AI wrogów), `src/tycoon.c` (Księga Rodziny + kronika), `src/script.c` + `src/story.c`
(język fabuły), `data/*.txt` (fabuła i mapy), `tools/` (generator map i czcionek).

Testy z obrazem (Linux, OSMesa): `./build/kronix_test --render --script plik.txt` — polecenie `shot x.bmp`
zapisuje zrzut ekranu; `--wav utwór 30 x.wav` renderuje muzykę do pliku.
