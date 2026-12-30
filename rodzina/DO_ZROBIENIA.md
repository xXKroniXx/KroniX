# KroniX: Rodzina. Wspólny plan

Cel: duża, realistyczna gra o mafii w Chicago 1932-34, z klimatem i jakością w stylu Mafii I i II. To wzór nastroju i jakości: własne miasto,
własne postacie, własna fabuła. W nawiasach punkty z listy 23 życzeń. Fabuła ze szczegółami jest w `SCENARIUSZ_SPOILERY.md` (zepsuje niespodziankę).

## Jak pracujemy
Zamiast robić osobno miasto, potem ludzi, potem fabułę, robimy **paczki, w które można zagrać**. Każda paczka to kolejny kawałek opowieści, a razem
z nim dopracowane miejsca, w których się dzieje, i ludzie, których się w niej spotyka. Po każdej paczce jest nowy exe i wersja na Maca.

## Fabuła w skrócie, bez zdradzania
- Vincenzo wraca z cichej wojny w Nikaragui, o której nikt w Chicago nie słyszał.
- Dzień 1 i 2: dom, rodzina, praca w warsztacie, sąsiedzi. Żadnej mafii, tylko poznawanie bohatera i jego ludzi.
- Dzień 3: coś się zaczyna. Dalej niespodzianka.
- Długie akty przed Księgą Rodziny, potem Księga i misje na przemian, kilka zakończeń zależnych od tego, jak traktowało się bliskich.

---

## Paczka 0. Żywi ludzie (22, 13, 20), robiona jako pierwsza, bo gra nią każda scena
Wszystkie postacie w grze mają trzymać jeden, wysoki poziom, nie tylko główne. Robimy własne, bez cudzego kreatora: tamten jest wzorem jakości.

**Ranni zamiast ludzi znikąd**
- [x] Po strzelaninie nikt nie pojawia się z powietrza. Mówi tylko ten, kto naprawdę tam był.
- [x] Trafienie w głowę zabija i czegoś się nie dowiesz. Trafiony w ciało pada bezwładnie, a potem może leżeć ranny: trzyma się za ranę, jęczy, czołga się.
- [x] Z rannym można pogadać, zanim straci przytomność: wypytać, opatrzyć, zostawić. Mówi różnie: ze strachu, na przekór, czasem śmiesznie.
- [x] Misje to pamiętają: gdy nikt nie przeżył, szukasz wskazówki po kieszeniach i wiesz mniej.

**Nikt nie pojawia się na oczach**
- [x] Ludzie wychodzą z drzwi, zza rogu, z auta albo z peronu. Nie wyrastają i nie znikają w polu widzenia.
- [x] Postacie ze scen przychodzą na miejsce i po rozmowie idą w swoją stronę.

**Ulica żyje bez gracza**
- [x] Kieszonkowiec rozgląda się, wyrywa kobiecie torebkę i ucieka, ona krzyczy, ktoś go goni. Możesz go zatrzymać, oddać torebkę, zatrzymać ją albo iść dalej.
- [x] Czternaście scenek na start: torebka, kapelusz na wietrze, kłótnia, oświadczyny, pijak i latarnia, zepsute auto, gość bez rachunku, łobuz z kapeluszem,
      bójka przed barem, kieszonkowiec, ślizgawka, czytelnik gazety, prorok i zgubiona teczka. Kolejne dopisuje się w `data/50_scenki.txt`.
- [ ] Później: dzieciak kradnie jabłko, pies z kiełbasą, stłuczka i awantura.
- [x] Każda scenka ma początek, środek i koniec grany ciałem, a nie napisem. Część jest po prostu zabawna.

**Ciało i twarz**
- [x] Mimika: 16 nastrojów (strach, złość, ból, śmiech, zdziwienie, pijany…), mruganie, wzrok, ruch ust zgodny z tekstem.
- [x] Piętnaście nowych twarzy, zmarszczki, które robi mimika, żywe oczy, nowe fryzury damskie. Córka dona jest ładną kobietą.
- [x] Ubrania szyte z prawdziwej tkaniny: spodnie, kamizelki, kołnierze, marynarki i suknie bez dziur i strzępów, przygaszone kolory epoki, granatowy mundur.
- [x] Potrącenie: przechodzień jest przeszkodą, zatacza się, odwraca i ma pretensje, czasem się przewraca.
- [ ] Kolejne animacje do sytuacji: potknięcie, szarpanina, wołanie, zmęczenie, zimno.
- [ ] Przejścia bez przeskoków, ruch zależny od wieku, tuszy, nastroju i pogody.
- [x] Lekkie wersje dla dalekich ludzi, żeby tłum nie zwalniał gry.

## Paczka 0d. Wielka baza postaci według planszy gracza (21, 22)
Plansza ma dziesięć typów: gangster, żołnierz mafii, szef, policjant, polityk, barman, kobieta, przestępca, cywil w kapeluszu, robotnik.
- [ ] Każdy typ jako przepis: budowa ciała, wiek, twarze, fryzury, zarost, strój, tkaniny, zniszczenie ubrania, postawa. Z jednego przepisu wychodzą dziesiątki różnych ludzi.
- [ ] Męskie twarze od nowa: mocniejsza szczęka i kości policzkowe, matowa skóra zamiast różowej, cień zarostu, gęste zaczesane włosy.
- [ ] Naturalne sylwetki: węższe ramiona, szczuplejsze rękawy, spokojna postawa bez rąk na biodrach.
- [ ] Brakujące stroje: długi fartuch barmana, garnitur bez krawata z rozpiętą koszulą, ogrodniczki pod szyję, sukienka z paskiem i kapeluszem z kwiatem, mundur z pasem i naszywkami.
- [ ] Tkaniny z bliska: tweed, jodełka, prążek, dżins; przybrudzenia u robotników, przetarcia u biednych.
- [ ] Klasa społeczna widoczna od razu; bohater na początku gry ubrany biednie.
- [ ] Arkusz porównawczy dla każdego typu: przód, bok, tył i twarz, obok planszy.
- [ ] Wsiadanie i wysiadanie: nogi i biodra przechodzą po drodze przez próg, drzwi i słupki (`debug wsiadanie`: ok. 90 miejsc na auto; samo siedzenie jest czyste, `debug kabina`: 0).
- [ ] Kołnierz munduru i marynarki z bliska: poszarpany brzeg; pukle włosów kobiet gładsze.
- [ ] Mimika w osobnym programie cieniowania, żeby wierzchołki miasta nie nosiły jej kodu.

## Paczka 1. Prolog: dzień 1 i 2 (8, 9, 19, 21)
- [ ] Fabuła na nowej mapie: cele, sceny i postacie w prawdziwych mieszkaniach i lokalach nowego miasta, zapis w trakcie.
- [ ] Zero teleportów: wszędzie się idzie albo jedzie, czas przeskakuje tylko przez sen.
- [ ] Samouczek wpleciony w życie: chodzenie, rozmowa, naprawa, jazda, zakupy, sen. Krótkie podpowiedzi, które znikają, gdy zrobisz to, o co proszą.
- [ ] Mieszkanie rodziny urządzone ręcznie: stół, sześć krzeseł, zegary, maszyna do szycia, pokój bohatera.
- [ ] Praca w warsztacie: naprawa silnika, dowóz aut, holowanie, dniówka i rachunki.
- [ ] Bohater w znoszonym płaszczu, bez auta, z kilkoma dolarami.
- [ ] Rodzina i przyjaciele z własnymi twarzami i ubraniami, siedzenie i jedzenie przy stole.
- [ ] Mała Italia i droga z dworca z charakterem: targ, kolejka po zupę, sprzedawcy, zaułki, pranie na sznurach.
- [ ] Pierwszy prawdziwy park: alejki, ławki, latarnie, fontanna, altana, plac zabaw, gołębie, ludzie.

## Paczka 2. Dzień 3 i Akt I (9, 12, 13, 19)
- [ ] Dzień trzeci, który wszystko zmienia, i jesień 1932. Misje za każdym razem inne: skradanie, naprawa po ciemku, pościg, bójka, wybory.
- [ ] Wytrych do aut, skradzione auto podpowiadane w pobliżu (bez znacznika na mapie).
- [ ] Wyprowadzka do własnego pokoju.
- [ ] Pierwszy garnitur szyty na miarę; ludzie inaczej reagują na biednego i na eleganta.
- [ ] Ubrania warstwami i materiał z własnym ruchem: poły płaszcza, krawat, spódnice, naciąg w zgięciach (22).
- [ ] Port, rzeźnie i targ przy Maxwell Street z własnym charakterem, zaułki, zużyte ulice.
- [ ] Bieganie za robotą: hala bokserska, karty, bilard.

## Paczka 3. Akt II: zima (1, 14, 22)
- [ ] Śnieg w całym mieście: zaspy, odśnieżone ulice, lód, para z ust, płaszcze i czapki.
- [ ] Jazda po lodzie i śnieżyca.
- [ ] Zimowe zachowania ludzi: para z ust, tupanie, ślizganie się, bitwa na śnieżki.
- [ ] Śródmieście świąteczne: wystawy, neony, dworzec, kino z filmem (13).
- [ ] Wille na wzgórzu, kręte drogi, las, zajazd.

## Paczka 4. Akt III: wojna i miejsce przy stole (12)
- [ ] Finał drogi do Księgi, duże sceny zbiorowe, wojna rodzin.
- [ ] Punkty orientacyjne w każdej dzielnicy, mosty zwodzone, tunel, tama, nabrzeża.
- [ ] Przejmowanie terenu w prawdziwych budynkach, za każdym razem innych i inaczej.

## Paczka 5. Akt IV: Księga Rodziny od nowa
Dziś to tabelki i przycisk "koniec dnia". Ma być miasto, które ciągnie za rękaw.
- [ ] **Dzień ma trzy pory**, a spraw jest zawsze więcej. Wszędzie sam nie zdążysz: co zrobisz osobiście, a co powierzysz ludziom?
- [ ] **Piątek to dzień wypłat.** Pensje, policja, raty. Brak pokrycia oznacza utratę szacunku, ucieczki i zdrady.
- [ ] **Telefon dzwoni.** Sprawy na czas dziejące się naprawdę: pożar lokalu, policja w drodze do magazynu, ktoś nie wrócił na noc.
- [ ] **Napięcie bohatera.** Niewyspanie i nerwy: drżące ręce, gorsze rozmowy, koszmary. Spada przy rodzinnym stole, w parku, po śnie.
- [ ] **Ludzie z krwi i kości.** Rodziny, długi, ambicje, przyjaźnie i zawiści. Obietnice trzeba spełniać. Zdrada zostawia ślady i można ją wykryć.
- [ ] **Biznesy to prawdziwe domy w mieście.** Widać, jak rosną, jak się w nich bawią i jak płoną. Towar jeździ ciężarówkami, które można napaść.
- [ ] **Rywale z planami.** Wywiad zdradza, co szykują, zanim uderzą.
- [ ] **Śledztwo na dowody.** Świadek, księga, zdjęcie: każdy dowód można stracić albo odzyskać w osobnej misji.
- [ ] **Zegar końca prohibicji.** Ceny alkoholu spadają, trzeba zdążyć przejść na legalne interesy.
- [ ] **Dom.** Zaniedbana rodzina odchodzi od stołu, a to zmienia zakończenie.
- [ ] Misje fabularne między dniami Księgi, Wystawa Światowa, letnie miasto, plaża i promenada.

## Paczka 6. Akt V i zakończenia
- [ ] Finał, w którym pomagają ci ci, którym pomogłeś. Kilka zakończeń.
- [ ] Stara mapa, stara fabuła i ich kod usunięte.

## Paczka 7. Życie i szlif (13, 15, 23)
- [ ] Radio z muzyką i wiadomościami o tym, co zrobiłeś. Kolejne scenki uliczne.
- [ ] Aktywności: wyścigi, łódki, taksówka, zlecenia poboczne.
- [ ] Pozostałe parki, plaże, cmentarz, trawa z bliska, więcej gatunków drzew.
- [ ] Płynność na słabych komputerach, w budynku rysować tylko to, co widać przez okna.
- [ ] Zasoby w osobnych paczkach (jeden plik na GitHubie może mieć 100 MB, exe ma już 60 MB).
- [ ] Drobiazgi: parkingi (policja, kino zachodnie, hotel Lexington, salon aut, gospoda), droga do farma_9, tory towarowe i wiadukty w 3D, wnęki okien
      w biurach, białe punkty na dalekich ścianach, zbyt ciemne dalekie dachy, smugi zamiast chmur.

## Do sprawdzenia we wnętrzach (2, 10, 18)
- [ ] Włamanie od początku do końca, kupno domu na własność, leczenie u lekarza po ranie, bilet do kina.
