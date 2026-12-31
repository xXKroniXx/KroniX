# KroniX Engine — historia zmian

Silnik rośnie razem z grami. Każda gra dopisuje tu, co wniosła do wspólnego kodu.

## Następna wersja
**Statki (`kx_ship`)**
* Kadłub, pokłady, ściany z otworami, relingi, schodnie, bulaje, okna i liny z kilku liczb. To samo wywołanie buduje siatkę i kolizje w ruchomej ramce `kx_level`, więc po statku chodzi się także wtedy, gdy płynie.
**Dźwięk:** `kx_fx_whistle` — gwizdek parowy statku albo parowozu z echem.
* Tablica świateł pomieszczeń (`R_NROOM`) ma 28 miejsc: przedostatnie należy do salonu statku.

## 2.9.5 — do środka autem i przez szybę
**Auto w otwartym wnętrzu (`kx_phys`)**
* `KxPhysWorld.inside`: gra mówi, czy punkt bryły jest w otwartej hali albo w bramie. Wtedy zderza się ona ze ścianami i sprzętami środka, a nie z bryłą domu, więc przez otwartą bramę wjeżdża się prosto z ulicy.
**Winda (`kx_elev`)**
* Sam przebieg jazdy, bez grafiki: wezwania i wciśnięte guziki, płynne ruszanie i hamowanie równo z piętrem, drzwi, które czekają na pasażera i nie zamykają się na nim. Gra dostaje zdarzenia (ruszyła, mija piętro, otwiera drzwi)
  i na nich opiera dźwięk, strzałkę nad drzwiami i wczytywanie piętra, do którego winda jedzie.
* Tablica świateł pomieszczeń (`R_NROOM`) ma 27 miejsc: ostatnie należy do kabiny, która jeździ między piętrami.
**Plan domu (`kx_house`)**
* `kxho_pane`: okno między dwoma pokojami (szyba albo mleczne szkło), widoczne z obu stron.
* `kxho_unsplit`: ścianka, która doszłaby do fasady w środku okna, odsuwa się razem z drzwiami w najbliższy filar. Całe piętro ma dalej tyle samo miejsca, a pokoje nie robią się węższe niż 1,35.
* Do 72 lamp na piętrze (wcześniej 48), żeby urządzone ręcznie mieszkanie mogło mieć kinkiety i lampy stojące.
* `kxho_visible`: patrząc z dworu tuż przy murze, silnik bierze pod uwagę także sąsiednie okna. Wcześniej pokój za nimi mógł zniknąć na ułamek sekundy.
**Drogi (`kx_road`)**
* `kxr_query`: pas zieleni kończy się przed pasami tak samo jak w siatce ulicy. Wcześniej środek przejścia na bulwarze był liczony jako zieleń i miał niewidzialny próg.

## 2.9.4 — ludzie na alejkach i test obrazu, który patrzy tam, gdzie trzeba
**Spacer po sieci ścieżek (`kx_path`)**
* `kxpa_go_at`, `kxpa_go`, `kxpa_go_pos`: przechodzień dostaje punkt na najbliższej alejce i idzie nią, na skrzyżowaniach skręca, na ślepym końcu zawraca. Trzyma się prawej strony, więc ludzie z naprzeciwka się mijają.
  Działa na tych samych danych, z których powstaje nawierzchnia, więc nikt nie schodzi na trawę.
* Okrągłe przeszkody (`KxPaths.om`): fontannę, pomnik czy klomb na środku placyku ludzie obchodzą łukiem. Alejka, która dochodzi do ulicy, kończy się równo z chodnikiem.
**Żywopłot bez szpar (`kx_hedge`)**
* `kxhg_piece`: odcinki jednego żywopłotu mają wspólny przekrój i ciągły wzór liści, więc łączeń nie widać także na nierównym terenie. Wolne końce i narożniki są zaokrąglone i schodzą się pod każdym kątem.
**Test `obraz`**
* Ujęcia „noc_deszcz”, „ulica” i „kabina” od początku (2.9.3) oglądały parking przy molo, bo kamera z poprzedniego ujęcia nie była wyłączana. Teraz stoją na prawdziwej ulicy i we wnętrzu auta.
* Linia zaczynająca się od `[0]` albo `[123]` działa tylko na wymienionych poziomach jakości. Najniższy poziom, bez cieni i odbić, ma własny wzorzec.

## 2.9.3 — prawdziwy bark
**Obojczyk i łopatka (`kx_skel`)**
* Staw barkowy nie jest przykręcony do klatki. `kxsk_shoulder` prowadzi go za ręką: ręka w górze unosi bark, wyciągnięta daleko do przodu go wysuwa, cofnięta ściąga.
  Do rzeczy tuż przed piersią (kierownica) bark się nie wysuwa.
* `kxsk_arm_reach`: zakres ruchu ramienia w każdym kierunku (w górę prawie pionowo, za plecy tylko kawałek). Gdy animacja prosi o więcej, łokieć obraca się wokół dłoni,
  a dłoń zostaje na miejscu (`kxsk_shoulder_fk`). Łokieć nie składa się ciaśniej, niż pozwala ciało.
* Ramię skręca się na całej długości (`kxsk_arm_plane`), a łokieć zgina się zawsze w swojej osi.
**Skóra i ubranie na barku**
* Wachlarz pięciu kości między łopatką a ramieniem (`kxsk_shoulder_skin`, `kxsk_shoulder_weights`). Skóra, koszula i marynarka rozciągają się na całym barku i pod pachą, a nie w jednym punkcie.
* W zgięciach (pacha, łokieć) światło liczy się z prawdziwej powierzchni materiału, więc złożona tkanina nie ma jasnych plam.
* Pochodne powierzchni w shaderze liczą się względem oka: daleko od środka mapy faktury nie tracą dokładności.
**Krawiec i testy**
* Tekstura skóry nie przechodzi przez szew siatki po uproszczeniu modelu (`szew_uv`).
* Kość bez wagi nie zostawia numeru w wierzchołku. Taki numer znaczył „punkt twarzy”, więc kawałki rękawów i przedramion ruszały się z mimiką. Test `stawy` tego pilnuje.
* `silnik_barku.py`: krawiec sprawdza stroje na tym samym barku, którego używa gra (11 poz). Test `stawy` mierzy też rozciąganie na barku i wyjście poza zakres, a `przeswity` ma 18 poz.
* Nowy test `obraz` (`r_image_stats`): sześć ujęć na każdym z czterech poziomów jakości porównuje barwę wody, trawy, bruku, deszczu nocą, ulicy i kabiny z wzorcem
  i szuka czarnych oraz wypalonych plam. Zepsuty shader nie przejdzie już niezauważony.

## 2.9.2 — miasto bez przeskoków i prawdziwe światła nocy
**Świat bez przeskoków (`kx_world` 2.0, `kx_pop`)**
* Kwartał z daleka i z bliska to ten sam rysunek z innej liczby trójkątów, a zmiana poziomu przenika się przez chwilę (`r_fade`), zamiast przeskoczyć.
  Poziom, który ma się pojawić, powstaje w tle, zanim będzie potrzebny (`kx_task_*`, `gm_prep`), więc budowa nie zatrzymuje klatki.
* `Wd.events`: zdarzenia (światła, wyloty pary) zgłaszają też dalsze poziomy, `kxwd_cell_at` mówi, do której komórki należy miejsce.
* `kx_pop` (`kxpop_*`): wykrywacz przeskoków. Kamera idzie ulicą, a silnik porównuje kolejne klatki po uwzględnieniu ruchu i wskazuje, co zmieniło się nagle.
**Gęsta sieć świateł na dworze (`r_lamps`)**
* Do 14 tysięcy stałych lamp. Kamera ma wokół siebie siatkę 96 × 96 oczek po 4 jednostki, każde pamięta osiem najważniejszych lamp, więc piksel liczy tylko te, które go oświetlają.
  Latarnie i neony świecą na chodnik, ściany, trawę, wodę, krople deszczu i ludzi, a mokra ulica odbija je w swoich barwach.
* `r_halo`: poświata wokół klosza bez widocznego brzegu, gęstsza we mgle i deszczu. Doklejane stożki i krążki światła zniknęły.
**Neony z rurek (`kx_neon`, `kxne_*`)**
* Napis z jednej kreski, wygięty z rurek szklanych: jasny rdzeń, barwny brzeg, w dzień matowe szkło. Pismo poziome i pionowe, ramki, biegnące żarówki, migotanie starej rurki.
**Drogi (`kx_road` 2.0)**
* Skrzyżowanie to jedna gładka powierzchnia: łuki krawężników liczone z obrysów wszystkich ulic, bez zachodzenia i wcięć. `kxr_conflicts` sprawdza całą sieć.
* `kxr_nopark`: odcinki bez parkowania (przystanki, bramy, hydranty).
**Wnętrza**
* `r_rooms_use` z listą pokoi i `kxho_mesh_rooms`: z ulicy rysują się tylko pokoje widoczne przez szyby. Okno wyżej niż sufit pokoju zostaje malowane (dotąd było przez nie widać niebo).
* `KxbtBuild.only`, `kxbt_mb_lod`: osobne zestawy z bliska i z daleka, także dla lamp i drobiazgów z prymitywów.
**Kolizje (`kx_coll`)**
* `KXC_SIGHT`, `kxc_los`, `kxc_los_wide`: czy coś widać zza rogu, z zapasem na boki. Tym samym pytaniem gra pilnuje, żeby ludzie i auta nie pojawiali się na oczach, i nie rysuje aut stojących za domami.
**Dźwięk (`kx_motor`, `kx_audio`)**
* `audio_horn`, `KxHornSpec`: klakson, który gra tak długo, jak długo trzyma się przycisk. Jedna albo dwie trąbki w tercji, miękki początek i koniec, bez ostrych wysokich tonów.
  `kx_fx_horn`: krótkie klaksony z ulicy z odbiciem od domów.
* `kx_fx_water`: chlust wody z fali, kropel i bąbli zamiast szumu. Koło w kałuży i coś wpadającego do rzeki brzmią inaczej.
**Ludzie**
* Głowa i tułów mają wspólny pierścień wierzchołków, barwę i światło, więc szyja nie ma szwu z żadnej odległości.
* Wąskie części stroju (ramiączka) biorą wagi kości z trójkąta skóry, na którym leżą, i nie wchodzą pod nią w żadnej pozie.
- Skóra: odblask słońca i nieba gaśnie razem z zacienieniem wierzchołka, więc pod brzegiem włosów i w fałdach nie ma białych iskierek.

## 2.9.1 — proporcje i światło
* `RCam.shx, shy, zn`: przesunięcie obiektywu i bliska płaszczyzna. Postać obok panelu menu stoi w swoim miejscu kadru bez skręcania kamery, więc się nie rozciąga,
  a kamera może stać dalej niż ściana pokoju i patrzeć przez nią wąskim kątem.
* Światło pokoi (`r_room_light`) obejmuje teraz wszystko, co stoi pod dachem: ludzi, auta, rzeczy i dłonie gracza, a nie tylko meble.
  Silnik wybiera pokoje dla każdego przedmiotu na procesorze, więc to, co stoi na ulicy, nie kosztuje przez to ani jednego kroku shadera.
* `human_clear_view`: ludzie w pasie między kamerą a tym, na co patrzy, nie zasłaniają widoku.
* Krawiec: tkanina spada z klatki prosto, siatka szycia ma na piersi równe oczka, a taśmy (szelki, krawat) układają się całą szerokością naraz.

## 2.9.0 — wnętrza
**Pokoje, które widać (`kxho_visible`)**
* Wzrok idzie z oka przez okna, łuki i otwarte drzwi, za każdym otworem coraz węższym klinem. Meble, drobiazgi i ludzie rysują się tylko tam, dokąd sięga.
  Umeblowany dom kosztuje przez to tyle, co widoczne pokoje (średnio jedna piąta), a test na 200 tysiącach promieni pilnuje, że żaden pokój nie znika za wcześnie.
**Bogatsze pokoje (`kx_house`, `kx_batch`)**
* `kxho_leaf`, `kxho_knob`: skrzydła drzwi z ramiaków i wypukłych płycin w czterech wzorach, okucia osobno (mosiądz, porcelana, żelazo).
* `KxhoStyle`: dwubarwne tapety i podłogi, boazeria w kwaterach, listwa do obrazów, firanki prawdziwie półprzezroczyste. `kxho_split` dzieli gotowy pokój.
* `kxho_fixture`: miska na łańcuchach i rozety, `kxho_light` jaśniejszy w głębi pokoju, a stół można dosunąć tak, żeby zostało do niego dojście.
* Żyrandole ze skanów: klosze i żarówki świecą mlecznym szkłem, a po zmroku lampy zapalają się już o szarej godzinie.
* `kxbt_add2`: jeden model, dwie barwy (drewno i obicie), więc jeden mebel daje dziesiątki odmian bez dodatkowych tekstur.
**Barwienie (`MK_DYE`, `vert_dye`)**
* Faktura z dwiema częściami, z których każdą gra barwi osobno: tło i wzór tapety, rama i obicie, farba i odrapany tynk.
**Słoje wzdłuż deski (`mb_layer_grain`)**
* Warstwy drewna same układają słoje wzdłuż dłuższego boku każdej deski.
**Szybszy start i mniej pamięci (`kx_jobs`, `kx_bc`)**
* `kx_parallel`: praca rozłożona na rdzenie. Tekstury powstają równolegle, a zapis na dysku nie jest potrzebny.
* `kx_bc`: kompresja BC3 i BC5 w silniku, więc dwieście czterdzieści warstw materiałów zajmuje na karcie czwartą część miejsca.

## 2.8.0 — szafa
**Ubrania w osobnych, pełnych częściach (`kx_wear`, `kxwe_*`)**
* Szafa jednej budowy ciała to zbiór całych rzeczy (koszula z kołnierzem i mankietami, kamizelka, marynarka, płaszcz), każda uszyta raz.
  `kxwe_compose` składa dowolny zestaw w chwilę: rzecz spodnia przechodzi w układ „pod wierzchnią”, zasłonięte miejsca znikają, a na brzegach zostaje cień.
  Dziesiątki strojów mieszczą się w pamięci jednego, a gracz może ubierać postać część po części.
* `KxDrape` / `r_drape`: poły płaszczy i spódnice układają się na nogach w biegu i na siedząco, w obrazie i w cieniu. Jedna funkcja w shaderze, bez symulacji.
* **Kontrola jakości wbudowana w silnik:** `kxwe_poke` liczy punkty obrazu, w których spodnia warstwa wychodzi spod wierzchniej, a `kxwe_gap` szuka dziur po wyciętych miejscach.
  Gra sprawdza tak każdy zestaw w czternastu pozach, z sześciu stron, przy każdym uruchomieniu testów.
**Tkaniny (`kxp_scan_even`)**
* Skan materiału bez plam i zagnieceń ze zdjęcia: zostaje sam splot, więc garnitur jest równy, a nie zamszowy.

## 2.7.0 — miasto z bliska
**Ulice (`kx_road`)**
* `kxr_rail`: szyny w jezdni z prawdziwymi łukami, także przez skrzyżowania. Kolejne linie jadą po wspólnym torze i nigdzie nie krzyżują się na skos.
* `kxr_isles`: wysepki w krawężniku na dużych skrzyżowaniach. Silnik sam znajduje miejsca, przez które nie prowadzi żaden pas, skręt ani tor,
  i dopasowuje do nich obrys. `kxr_query` widzi je jako `KXR_MEDIAN`, więc grunt, piesi i plan miasta zgadzają się bez dodatkowej pracy.
* Skrzyżowania i odcinki dzielą te same punkty przekroju, a wszystkie poziomy szczegółu ten sam podział. Znikły jasne kropki i szpary na łączeniach.
**Otwory w gotowej siatce (`mb_punch`, `KxHole`)**
* Wycina obrócone prostokąty z poziomych trójkątów (chodnik, trawnik, dach). Faktura, barwa i światło na brzegu zostają ciągłe.
  Tak powstają zejścia do piwnic, a nadają się też studzienki i świetliki.
**Liście i trawa (`kx_leaf`, `r_grass`)**
* `kx_leaf` (`kxlf_*`): liście lecące z drzew i podrywane z ziemi przez wiatr, auta i kroki. `kxw_leaf_rate` podaje ich liczbę z daty i pogody.
* `r_grass`: źdźbła wystające z murawy, ruszające się na wietrze, tylko tam, gdzie naprawdę jest trawnik.
**Przewody (`mb_wire`)**
* Druty o stałej grubości na ekranie: nie migoczą i nie znikają w oddali. Trakcja tramwajowa, słupy telegraficzne, przyłącza do domów.
**Kolej (`kx_rail`) i podróżni**
* Składy różnej długości i wagony silnikowe, więc ten sam moduł prowadzi kolej i tramwaje. `KxBody.walkIn`: wejście do pojazdu, który stoi, z ziemi.
**Obraz**
* Mgła liczyła się dwa razy, przez co dalekie miasto było za ciemne i za szare. Dalekie okna świecą tak samo jasno jak bliskie.
* Wysokie chmury nie układają się już w promienie rozchodzące się od gracza.

## 2.6.0 — żywe twarze i szyte ubrania
**Mimika (`anim/kx_face`, `kxf_*`, `r_face*`)**
* Stan postaci (nastrój, mowa, na co patrzy) zamienia się w 21 składowych mimiki, powieki, żuchwę, kierunek gałek ocznych i rumieniec.
  Jest 16 nastrojów, mruganie, skoki wzroku, krótkie grymasy (`kxf_flinch`) i usta zgodne z literami wypowiadanego tekstu.
  `kxf_mood_of_text` zgaduje nastrój z samego zdania, więc istniejące dialogi ożywają bez dopisywania czegokolwiek.
* Kształty twarzy liczy karta graficzna z jednego bufora. Zmarszczki pojawiają się tam, gdzie skóra naprawdę się marszczy (czoło, brwi, oczy, usta).
* Skóra ma pory i miękkie światło, a oko (`MK_EYE`) mokrą rogówkę z tęczówką w głębi. Powieka zasłania mu niebo, więc oczy nie są szklane.
**Krawiec (`tools/cloth`)**
* `kx_cloth` układa ubranie na postaci jak prawdziwą tkaninę: ciężar, sztywność, tarcie o ciało, szwy i naddatek. Liczy się to raz, przed wydaniem gry,
  a gra dostaje zwykłą siatkę z fałdami, więc na słabym komputerze nie kosztuje to nic.
**Cienie**
* Miękki brzeg cienia nie ma już szumu, który na ubraniach wyglądał jak kreskowanie.

## 2.5.0 — małe sztuki na ulicy
**Reżyser scenek (`core/kx_stage`, `kxst_*`)**
* Scenki grane w otwartym świecie przez zwykłych przechodniów opisuje się tekstem: role, warunki, godziny i osobna kolejka kroków dla każdej roli.
  Aktorzy umawiają się znakami (`sign`, `wait`), wybierają losowo albo według warunku (`chance`, `if`) i skaczą do etykiet.
* Silnik pilnuje kolejności, a gra daje dwie funkcje: „wykonaj krok” i „czy warunek jest spełniony”. Świat może w każdej chwili przerwać kolejkę
  roli i przenieść ją do etykiety (na przykład gdy gracz złapał złodzieja), a pozostałe role grają dalej.
* Wybór scenki uwzględnia wagę, godzinę, warunki i to, co było niedawno. Moduł nie przydziela pamięci w trakcie gry i nie zna ani mapy, ani postaci.

## 2.4.0 — prawdziwe niebo, deszcz 3D, jazda z charakterem, nowy głos silnika
**Niebo (`render_niebo.h`, `kx_weather`)**
* Barwę nieba liczy rozpraszanie światła w atmosferze, więc świty, zachody i zmierzch wychodzą same z położenia słońca. Chmury są trójwymiarowe,
  zasłaniają się nawzajem i świecą na brzegach pod słońce; pokrycie, burzę i mgłę bierze silnik z pogody.
* Całe niebo mieści się w mapie HDR liczonej po jednym małym kaflu na klatkę. Koszt jest stały i nie zależy od rozdzielczości ekranu.
  Z tej samej mapy korzystają odbicia w lakierze, szybach i wodzie oraz mgła, a cień chmur na ziemi pochodzi z tego samego pola gęstości.
* Prawdziwe położenie słońca i księżyca (`kxw_body`, `kxw_moon`), faza księżyca z daty, gwiazdy krążące wokół bieguna, błyskawice z odnogami.
**Deszcz (`render_opad.h`)**
* Krople stoją w świecie w trzech strefach do 32 jednostek, za każdym razem spadają w inne miejsce i zacinają zgodnie z ruchem kamery.
  Zamiast obrazków rozbryzgów lecą po łuku małe odpryski, a na ziemi zostaje krąg.
* Krople na szybie załamują prawdziwy obraz ulicy, a warstwa wody go rozmazuje. Spływ zawsze idzie w dół.
**Świat wielkości miasta (`kx_road`, `kx_world`)**
* `kx_road`: sieć ulic jako krzywe z przekrojem. Z jednego opisu powstaje siatka jezdni, krawężników i chodników, zaokrąglone narożniki, linie i
  przejścia, tor każdego pasa, łuki skrętów i wysokość gruntu pod kołem, więc pasy zawsze zgadzają się z tym, co widać.
* `kx_world`: komórki na kilku poziomach szczegółowości. Czas klatki zależy od zasięgu widzenia, nie od wielkości mapy (sprawdzone na 5 × 5 km).
* `MK_FACADE`: tysiące okien na odległość bez geometrii, z roletami i światłami wieczorem. `VB_BLEND`: płynne przejścia faktur gruntu.
  Duże powierzchnie nie pokazują już powtarzającego się wzoru.
* Rysowanie względem kamery: kilometry od początku układu nic nie drga i nie migocze.
* `KxWaterField`: morze, jezioro i rzeka z jednej mapy odległości od brzegu.
* `kx_walk`: piesi na tej samej sieci ulic. Trasa prowadzi chodnikami i przez pasy (A* po narożnikach), a `kxwk_round` daje spacer wokół kwartału.
* `kx_plan`: plan miasta rysowany z ulic w dowolnym powiększeniu, z nazwami wzdłuż ulic. Ten sam rysunek zasila minimapę.
* `mb_line` (`VB_LINE`): linie na jezdni liczone w shaderze, więc są ostre z bliska i nie migoczą z daleka, a przerywane i starte nie kosztują siatki.
* `kx_minimap`: okno 1024 px odświeżane po kawałku, bez skoku czasu klatki przy przesuwaniu.
* Matowe powierzchnie nie odbijają już ostrych chmur, a mur wysoko nad ziemią nie osłania jej przed deszczem.
**Kolej i kilka poziomów (`kx_rail`, `kx_level`)**
* `kx_rail`: linie z łuków i prostych, składy z rozkładem, stacje z otwieraniem drzwi, zajętość wspólnych torów i skrzyżowań, czas do odjazdu
  (`kxrl_eta`). Test `rodzina/tests/silnik/tory.c` pilnuje, żeby składy się nie zderzały i nie utykały.
* `kx_level`: podłogi, schody i ściany ponad gruntem, także w ruchu. Kto stoi w wagonie, jedzie razem z nim (`kxlv_carry`), a ściany drzwiowe
  włącza się i wyłącza. Nadaje się do peronów, wagonów, statków, wind i pięter budynków.
* `audio_train`: głos pociągu liczony na żywo z prędkości, hamowania, łuku i tego, czy słuchacz siedzi w środku.
* `r_dry_box`: ruchomy dach. Krople kończą lot na dachu jadącego wagonu, a w środku nie pada i nic nie moknie.
* Tabela materiałów leży w buforze karty graficznej i mieści 256 warstw (było 160).
**Wnętrza bez ekranu wczytywania (`kx_house`, `kx_batch`, `render_pokoj.h`)**
* `kx_house`: z obrysu domu i otworów w elewacji powstaje piętro z pokojami, drzwiami, schodami, kolizją i światłem. Ścianki nie przecinają okien,
  a meble (`kxho_fit`) nie zastawiają drzwi ani przejść. `kxho_path` prowadzi ludzi przez drzwi, `kxho_fixture` stawia stałe wyposażenie.
  Strefa 2 oznacza miejsce zajęte przez coś z własną kolizją. Wszystko jest powtarzalne z ziarna i buduje się dopiero, gdy gracz podchodzi.
* `kx_batch`: umeblowany pokój to jedna siatka i jedno polecenie rysowania, z bliska dokładna, z daleka i w cieniach uproszczona.
* `r_room`: pokój w otwartym świecie ma własną siatkę światła z okien i lamp. W środku nie świeci niebo ani latarnie i nie pada.
  `r_room_out` oddaje ulicy wnęki przed cofniętymi drzwiami (`kxho_porches`), więc próg nie świeci światłem ze środka.
* `kxc_hollow`: dom z urządzonym wnętrzem przestaje być pełną bryłą, a ścian pilnuje `kx_level`. `gm_upload_indexed`: siatka z gotowych indeksów,
  `r_eye`: położenie kamery bieżącej klatki.
**Pociski (`kx_bullet`, `kx_ray`)**
* Każdy nabój leci przez świat z własną prędkością, opadem i oporem powietrza. Materiał (`KxblMat`) decyduje, czy go zatrzyma, przepuści
  osłabionego, czy odbije pod małym kątem. Seria to jeden strzał z opóźnieniem, a `kxbl_lead` liczy wyprzedzenie ruchomego celu.
* `kxtris_*` trzyma trójkąty siatki w kratce (około 27 bajtów na trójkąt, kwartał miasta w niecałe 2 ms), więc trafia się w to, co widać.
  `kxs_ray` robi to samo dla świata doczytywanego kawałkami, a `kxp_ray` dla brył fizyki.
* `r_decal` rysuje ślad na dowolnej powierzchni: dziurę w murze, blasze i desce, gwiazdę pęknięć na szybie, plamę.
**Jazda i dźwięk**
* `kx_drive`: przyczepność zależy od obciążenia koła (`loadSens`), opona układa się na drodze `relax`, osobny stabilizator tyłu (`antirollR`),
  ręka na kierownicy rozpędza się i zwalnia, a puszczoną kierownicę prostują koła. `limit` to ogranicznik prędkości, `eco` łagodny pedał
  i wcześniejsze biegi: razem dają tryb jazdy przepisowej.
* `kx_motor` napisany od nowa: gładkie garby ciśnienia zamiast trzasków, dwukomorowy tłumik, rezonans ramy i kabiny, szum gazów, odbicie od domów.
  Przy równej jeździe głos przycicha, pod gazem warczy. Interfejs bez zmian.
* `kx_board`: dłonie odrobinę poniżej środka koła (`KXB_HOLD`), łokcie opuszczone, nadgarstki proste.
* `kx_board`: siedzący dopasowuje się do auta. Kąt stopy wynika z łydki, pięta stoi na podłodze, a palce na pochyłej ściance (`toe`, `rise`),
  stopy mieszczą się we wnęce na nogi (`well`, `wellOut`), kierowca trzyma kolana po obu stronach wieńca (`knee`), a w ciasnej kabinie łokcie
  przy ciele (`tight`). Wymiary buta i nogi podaje gra w `KxFigure`. Ruch wsiadania i wysiadania to tablica liczb (`kxb_tune`), którą gra może
  dobrać pomiarem przenikania.
* `kxw_grip`: deszcz odbiera najwyżej 12% przyczepności.
**Zderzenia (`kx_phys`, `kx_coll`, `kx_nav`)**
* Bryły stykają się prawdziwymi pudłami (rozdzielające osie, przycięta ściana, krawędź z krawędzią), a nie kulami. Drugie pudło `topHe`/`topC`
  oddaje kabinę auta. `impactBy` mówi, w co ciało uderzyło, a siła zderzenia to suma impulsów pary, więc nie zależy od liczby punktów styku.
* `kxc_enable` wyłącza i przywraca pojedynczą przeszkodę (przewrócona latarnia), `kxc_near` podaje przeszkody w pobliżu do planowania drogi.
* `kxn_box_step` sprawdza ściany także między narożnikami i przyjmuje do 16 pudeł: postać nie klinuje się między autem, słupem i murem.
**Strumień terenu (`kx_stream`)**: `kxs_invalidate` przebudowuje kawałek świata w tle, a stary widać do chwili podmiany.
**Dźwięk**: miksowanie zeruje liczby zdenormalizowane. Wygasające filtry silników potrafiły zająć dwie trzecie czasu całej symulacji.

## 2.3.0 — szkielet człowieka z prawdziwym zakresem ruchu
**Nowy moduł `anim/kx_skel`**
* Dłoń to 19 stawów opisanych 21 kątami. Każda poza przechodzi przez zakres ruchu człowieka (`kxsk_rom`), więc palca nie da się wygiąć w drugą
  stronę, a mieszanka dwóch póz (`kxsk_mix`, `kxsk_follow`) też zostaje w zakresie.
* Nadgarstek ma owalny zakres (zgięcie 72°, wyprost 62°, na boki 20° i 34°) z miękkim kresem: `kxsk_wrist_limit`, `kxsk_wrist_fix`.
  Obrót dłoni wokół własnej osi robi całe przedramię (`kxsk_twist`), tak jak u człowieka.
* Chwyt z dotyku: `kxsk_grasp` zamyka palce staw po stawie i zatrzymuje je na powierzchni przedmiotu opisanego kilkoma bryłami (`KxShape`:
  kapsuła, pudło, pierścień); `kxsk_bar` robi to samo dla każdego trzonka. Nowa broń albo narzędzie nie wymaga ręcznego ustawiania palców.
* `kxsk_arm`, `kxsk_arm_bar`, `kxsk_arm_palm` — ręka całej postaci sięga do przedmiotu. Łokieć sam szuka położenia, w którym nadgarstek
  jest prosty; gdy to nie wystarcza, dłoń przetacza się wokół trzymanego miejsca, a nadmiar skrętu przejmuje ramię.
**Skóra**
* Do czterech kości na wierzchołek (`gm_upload_skin`, `gm_upload_lods(…, skin4)`) i do 100 kości w siatce. `kxsk_half` daje półobrót na zgięciu,
  więc knykcie i łokcie nie zapadają się i nie rozciągają. `r_draw_skin`: daleka postać nie wysyła kości palców.
**Zmiany w istniejących funkcjach**
* `kxh_forearm(g, h, axis, elbow)` — bez kąta maksymalnego, zakres pilnuje sam; zwraca wysiłek nadgarstka.
* `kxh_rim(g, grip, lo, hi, arm, o)` — jeden chwyt przetaczany wokół rury zamiast zestawu gotowych póz.
* `kxh_track` zwraca, na ile dłoń jest wolna (`KxHandKey.free`), a `kxh_ease` prostuje wtedy nadgarstek.
* `kx_board`: dłonie za kwadrans trzecia (`KXB_HOLD`), cztery palce za wieńcem i kciuk od strony kierowcy; `KxSeat.restBar` i `KxStance.rim`
  mówią, kiedy podczas wsiadania dłoń trzyma już wieniec.

## 2.2.0 — ręce, które naprawdę kręcą kierownicą
* Jeden kąt kierownicy dla wieńca, dłoni z oczu i rąk postaci z zewnątrz: `kxb_wheel_turn` (z kąta kół, rusza się razem z nimi, ale szerzej),
  `kxb_wheel_follow` (wygładzenie), `kxb_wheel_at` i `kxb_wheel_grip` (gdzie na wieńcu jest dłoń). Dłoń jedzie z wieńcem i go nie puszcza.
  Zastępuje `KxWheelHands`/`kxb_wheel_hands`; `kxb_seated` przyjmuje teraz obrót kierownicy [rad, + w lewo].
* `kxh_rim` — dłoń na wieńcu albo rurze: kilka dopasowanych chwytów mieszanych według tego, skąd dochodzi przedramię. Łokieć omija koło i drzwi.
* `kxh_upper` — rękaw zginany w łokciu i zakończony na barku, więc przy rozglądaniu się nie widać uciętej ręki.
* `tools/people/chwyt.py` (w grze): funkcja `wieniec` liczy taki zestaw chwytów dla rury dowolnej grubości i promienia.

## 2.1.1 — koła zawsze na ziemi
* `kxv_settle` — auto od razu w spoczynku: nadwozie równolegle do podłoża, resory ugięte pod ciężarem, każde koło na ziemi.
  Robi to samo `kxv_create`, więc zaparkowane (uśpione) auta nie zapadają się w jezdnię; wołaj po przestawieniu śpiącego auta.
* Na pochyłości odległość koła od ziemi liczona jest wzdłuż resoru, a nie w pionie (auta na zboczach nie siedzą za nisko).
* `kxv_wheel_y` — wysokość środka koła do rysowania, z bieżącego położenia nadwozia.

## 2.1.0 — jazda, deszcz, woda, reżyser kamery i Mac
**Jazda i pojazdy**
* `phys/kx_drive` — zespół napędowy z danych auta (`KxCarSpec` + `kxv_tune`): krzywa momentu, sprzęgło, skrzynia, mechanizm różnicowy,
  hamulce i opony, które ślizgają się i blokują. Do 96 pojazdów (`KXP_MAXVEH`).
* `audio/kx_motor` — głos silnika liczony cylinder po cylindrze (rozrusznik, wydech, przekładnia, strzały w tłumik) oraz opony i wiatr
  (`audio_motor`, `audio_road`).
* `anim/kx_board` — wsiadanie i wysiadanie ze szkieletu pojazdu: `kxb_enter/exit/seated`, dłonie na kierownicy (`kxb_wheel_hands`),
  `kxb_limb` (kończyna z dwóch kości), `kxb_pole` (łokieć nie przeskakuje), `kxb_mix`, `kxb_reach`.
* `anim/kx_head` — głowa kierowcy na sprężynie; `RCam.roll` — przechył kamery.
* `r_mirror_*` — działające lusterko; `gfx/kx_trail` + `r_mark` — ślady opon i koleiny.

**Deszcz i woda**
* Mapa dachów (`RSH_RAIN`): sucho pod markizą, wiaduktem i drzewem. Mapa gruntu (`r_ground_map`) prowadzi wodę do rynsztoków i kolein,
  `r_puddle_at` mówi fizyce to samo, co widać. `MK_GROUND` — nawierzchnie, na których stoją kałuże.
* `r_glass_wet` — krople i strugi na szybach oraz wycieraczka; `audio_rain_roof` — deszcz bębniący o dach.
* `gfx/kx_water` + `r_water` — rzeki, stawy i jeziora: głębokość, nurt, fale, przybój, piana, odbicia, widok spod wody. Procesor
  i shader liczą tę samą falę (`kxwa_h`), więc rzeczy unoszą się na tym, co widać. `r_water_dry` — suche wnętrze pływającego auta.
  Woda zasłonięta przez domy prawie nic nie kosztuje (zapytanie o widoczność, rzadsza siatka).
* `KxPhysWorld.water`, `KxBody.buoy/trim/wet` — wyporność i nurt; `audio_shore`, `audio_under` — brzeg i tłumienie pod wodą.

**Kamera i ludzie**
* `gfx/kx_director` — reżyser kamery: sam układa ujęcia rozmów i wstawek, nie wchodzi w ściany; `r_dof` — głębia ostrości.
* `anim/kx_hands` — dłonie z widoku oczu: chwyty, klucze w czasie, przedmiot niesiony w dłoni.
* `kx_ragdoll` startuje z bieżącej pozy; `kxa_end` z wysokością miednicy, `kxa_set` z kierunkiem, przenikanie gestów.
* `phys/kx_rope` — wąż, lina, kabel. `kxn_box_step` — omijanie prostokątów (auta) po widoczności narożników.
* `r_portal_*`, `r_clip` — widok przez otwarte drzwi do innego świata. `r_near_cut` — własne ciało nie zasłania kamery.

**Obraz i interfejs**
* Trzy zestawy cieni (`REnv.interior`: plener i dwa pokoje), `r_flame`, `r_puff_seed`, `d2_image_quad`, `kxp_scan_saturation`,
  36 kości na siatkę (`KX_MAX_BONES`).
* `gfx/kx_minimap` — gładka, obracana minimapa budowana po kawałku.

**Narzędzia**
* `KX_WAV=plik` zapisuje cały dźwięk z testu, `kx_film` nagrywa film, `KX_DRAWALL=1` rysuje każdą klatkę, `KX_NOMIRROR=1` wyłącza lusterko,
  `KX_DUMP_LAYER` zrzuca warstwę tekstury.

**macOS**
* `platform/macos.c` — okno, OpenGL core, mysz, klawiatura, pad i dźwięk na Macu (Apple Silicon i Intel) w czystym C: biblioteki
  systemowe ładują się przy starcie, więc aplikację można zbudować także z Linuksa (`zig cc`), bez SDK Apple.
* `platform/macos_atrapa.c` — udawany system Apple na Linuksie: scenariusz klawiszy i myszy, zrzuty, kontrola typów wywołań.
* `kx_pak_open` — zasoby obok programu (na Macu w `Contents/Resources`), gdzie indziej dalej wtopione w plik.
* `g_cfg.maxPix` — limit pikseli świata 3D na ekranach Retina/4K; interfejs zostaje w pełnej ostrości.
* Pomiar czasu karty bez liczników GPU (`glFinish` co kilkanaście klatek), także gdy sterownik zwraca same zera.
* Kontrola zgodności: `KX_GLCHECK=1` (każde rysowanie: `glValidateProgram`, bufor, `glGetError`), `KX_DUMP_SHADERS=katalog` (shadery do `glslangValidator`).

**Do poprawienia w starszych grach**: `r_shadow_dirty` ma numer zestawu, `kxa_end` i `kxa_set` dodatkowe argumenty, a silnik i skrzynię auta ustawia `kxv_tune`.

## 2.0.0 — skany, prawdziwi ludzie, pogoda i lekkość
**Obraz**
* Materiały PBR ze skanów: tablice kolorów i normalnych, `r_set_material(warstwa, …)`, odbicia nieba i ulicy,
  mokre nawierzchnie i kałuże (nisko odbijają zabudowę, nie samo niebo), krzywa barw AgX.
* `core/kx_pak` + `gfx/kx_img` — pakiet zasobów wbudowany w `.exe` (JPG przez stb_image, zlib).
* `gfx/kx_weather` — pogoda jako ciągły proces: słońce i temperatura z daty, front, deszcz, śnieg, wysychanie, `kxw_env` → `REnv`.
* `r_draw_glass` (szyby), `r_deform` (wgniecenia bez przebudowy siatki), `r_portrait_*` (ikony i portrety 3D),
  `r_backdrop` (rozmyty kadr pod menu), `g_spaceK` (skala wnętrz), `mb_uvXZ`.

**Ruch**
* `anim/kx_anim` — baza klipów, mieszanie póz, nakładki na część ciała, przestawianie stóp przy skręcie, poziom głowy.
* `anim/kx_ragdoll` — szmaciana lalka i powrót do animacji; dwie kości na wierzchołek.
* `kxn_grid_path` (cała droga z wagami), `kxc_steer` (omijanie przeszkód).

**Interfejs**
* `gfx/kx_ui` — animowane panele, klawisze, mierniki, promienie art déco; `d2_track`, `d2_arc`, `d2_clip_circle`, `d2_mask`.

**Wydajność**
* Cienie w trzech przebiegach (`RSH_STATIC` pamiętany między klatkami, `RSH_DYN` postacie i auta, `RSH_FAR`);
  po zmianie nieruchomego świata wołaj `r_shadow_dirty(zestaw)`.
* Shader świata w trzech wersjach (`g_cfg.tier`), tekstury w połowie rozmiaru (`texLow`), gęstość szczegółów (`detail`),
  wyostrzanie przy obniżonej skali.
* **Automatyczna jakość**: `r_auto_level(poziom, min, max)` — gra dostaje decyzję „lżej / ładniej” po ustabilizowaniu pomiaru.
* `gm_stream_prepare` / `gm_stream_upload` — siatka przygotowywana porcjami w kilku klatkach (koniec przycięć przy wczytywaniu kwartałów),
  trójkąty ułożone od największych: `r_draw_cut` pomija drobiazgi w oddali. `mb_cluster` — uproszczona siatka na daleki plan.
* Pomiar: `KX_BENCH`, `kx_prof_bench`, `r_tag` (trójkąty wg grup), klatki rozgrzewkowe.
* `g_headless` — testy bez okna nie czytają ani nie zapisują ustawień gracza.

**Zmiany łamiące zgodność**: `r_shadow_begin` przyjmuje rodzaj przebiegu, `gm_upload_stream` zastąpiły `gm_stream_*`.

## 1.7.0 — gładkie bryły i indeksy
* **gfx/mesh** — `mb_surf` (gładka powierzchnia z funkcji parametrycznej, normalne liczone z sąsiadów),
  `mb_loft` / `mb_loft_z` (bryła rozpięta na przekrojach `MbRing` — postacie, wazony, płaszcze, poduszki)
  i `mb_ring_pt` (punkt na takiej bryle — guziki, klapy, paski leżą dokładnie na powierzchni).
* **Indeksowane siatki**: `gm_upload` skleja identyczne wierzchołki i rysuje przez `glDrawElements`
  (mniej pracy karty przy tych samych modelach). `gm_upload_raw` pomija sklejanie — dla siatek budowanych
  w trakcie gry, gdzie liczy się czas wysłania (kwartały z `kx_stream`).
* **core/kx_prof** — `KX_ENV(nazwa)`: zmienna środowiskowa czytana raz na miejsce wywołania
  (przełączniki diagnostyczne nie kosztują już nic w każdej klatce).
* Pojazdy: wspomaganie kierownicy zależne od prędkości (`assist`, `steerFade`).
* Nowe wejście `BTN_CROUCH` (Ctrl / C, lewy spust pada).

## 1.6.0 — szukanie drogi
* **core/kx_nav** — nowy moduł: `kxn_grid_step` (najkrótsza droga po kaflach w stałym oknie wokół
  postaci, koszt niezależny od wielkości mapy) i `kxn_graph_dist` (odległości po sieci ulic od punktu
  na odcinku — pościgi, dostawy, nawigacja). Bez alokacji.

## 1.5.0 — duże światy i światło dnia
* **gfx/kx_stream** — nowy moduł: strumieniowanie dużych map kwartałami. Gra podaje funkcję budującą
  siatkę kwartału (szczegółową albo uproszczoną); silnik trzyma szczegóły tylko wokół gracza, resztę
  rysuje jako LOD. Budowa i wysłanie do GPU idą w osobnych klatkach, `msBuild`/`msUpload` pokazują
  najgorszy czas (wykrywanie przycięć).
* **Cienie słońca**: dwie kaskady 2048 px z miękkim filtrem (`r_shadow_begin/end`), daleka kaskada
  jest buforowana i rysuje LOD. `RCfg.shadows` 0–3.
* **Niebo**: proceduralne chmury i tarcza słońca (`REnv.clouds`), mgła podbarwiona słońcem, odbicia
  nieba w wodzie, szybach i lakierze, falowanie wody, liście prześwitujące pod światło.
* **Kolor**: krzywa tonalna zachowuje odcień (koniec z przesyconą czerwienią i żółcią w cieniach).
* Deszcz mieszany półkryjąco — widoczny także na jasnym niebie.
* `VF_WINDOWS` — tekstury dalekich fasad: w dzień szyby ciemne, po zmroku zapalone.
* Fizyka: wysokość podłoża zależna od poziomu (wiadukt nad ulicą), bariery, 480 brył.
* Nowe wejście `BTN_MAP` (klawisz M).

## 1.4.0 — fizyka
* **phys/kx_phys** — nowy moduł: bryły sztywne (prostopadłościany, kule) z kwaternionami,
  tensorem bezwładności, tarciem i sprężystością; zderzenia impulsowe (podkroki + iteracje),
  korekcja zagłębień, usypianie i budzenie brył. Świat statyczny opisany funkcjami gry:
  wysokość podłoża, siatka ścian, rekwizyty z `kx_coll`.
* Pojazdy (`kxv_*`): 4 koła na zawieszeniu sprężyna + tłumik (z zaworem), koło „wtacza się”
  na krawężnik, opony z krzywą poślizgu i elipsą przyczepności, napęd na tył, automatyczna
  skrzynia 3-biegowa z obrotami (do dźwięku), hamulec ręczny, opór powietrza i toczenia,
  mnożnik przyczepności (mokra jezdnia). Przechyły, nurkowanie, poślizgi i dachowanie
  wynikają z symulacji. Siła uderzenia na bryłę (`impact`) — dźwięki i uszkodzenia.
* Postacie jako kinematyczne kule (`kxp_push_sphere`): przepychają lekkie przedmioty,
  ciężkie (auta) je zatrzymują. `kxp_query_sphere` — wyszukiwanie brył w pobliżu.
* Przycisk `BTN_JUMP` (Spacja / prawa gałka pada): skok, hamulec ręczny. Spacja nie jest już
  drugim klawiszem „akcji”.

## 1.3.0 — wydajność, kolizje, pora dnia
* **core/kx_prof** — profiler klatki: czasy sekcji CPU, czas GPU (zapytania czasowe, opcjonalne),
  FPS i najgorsza klatka; nakładka F3 (`d2_prof_overlay`); headless: `KX_BENCH=1`.
* **core/kx_coll** — kolizje statyczne: koła i obrócone prostokąty w siatce kubełków,
  `kxc_resolve` wypycha postać (ślizganie po krawędziach), maski (piesi, auta, pociski).
* Renderer: odrzucanie spoza kadru (`r_visible_box/sphere`), zasięg rysowania z mgły
  (`r_fog_far`), dynamiczna rozdzielczość (`g_cfg.dynres`, trzyma 60 FPS), FXAA zamiast MSAA
  w niższych presetach (`g_cfg.fxaa`), pamięć podręczna lokalizacji uniformów, statystyki
  (`r_stats`). Tańsze SSR (22 kroki) i SSAO (8 próbek, tylko blisko).
* Światła stożkowe `r_spot` (reflektory). Pora dnia: `r_env_lerp` (płynne przejścia
  otoczenia), `r_set_night` + flaga `VF_NIGHT` (okna, neony i szyldy świecą tylko nocą).
* Deszcz jako smugi z trójkątów o grubości w jednostkach świata (widoczny w każdej rozdzielczości).
* Odporność na NaN: stożki światła, SSAO, SSR, bloom i shader świata (koniec z białymi plamami).
* Poprawka: `mb_sphere` budowało sfery odwrócone (widoczna tylko tylna połowa od środka).
* `v3norm` dla wektora zerowego zwraca „w górę” zamiast zera; przycisk `BTN_QUICK`.
* Wniesione przez „KroniX: Rodzina” (w kodzie gry, kandydaci do silnika): zegar i pogoda,
  sklepy z wnętrzami, siadanie na meblach, wrogowie wchodzący drzwiami, włosy z bezwładnością.

## 1.2.0 — pojazdy i miasto z detalami
* `mb_arch_z()` — łuk wokół osi Z (błotniki, sklepienia, arkady, mosty).
* `mb_beam()` — belka o przekroju kwadratowym między dwoma dowolnymi punktami
  (zastrzały, kratownice, rusztowania, dźwigary) — koniec ze „schodkami” z prostopadłościanów.
* Wskazówki materiałowe dla gier: kolor lakieru to kolor wierzchołka mnożony przez jasną
  warstwę tekstury z wysokim połyskiem w alfie (w „Rodzinie”: `L_PAINT`, `L_CHROME`, `L_TIRE`);
  ciemne tekstury metalu zostawiamy dla stali surowej.
* Wniesione przez „KroniX: Rodzina”: 8 modeli aut z własnym prowadzeniem, przechodnie na
  chodnikach, kolejka nadziemna z ruchomym pociągiem, wieżowce z uskokami, neony na dachach
  (kod w grze — kandydaci do przeniesienia do silnika przy następnej grze).

## 1.1.0 — grafika „mokrego miasta”
* Odbicia ekranowe (SSR) na mokrych i wodnych powierzchniach: odbijalność zapisywana w kanale
  alfa bufora HDR, marsz promienia po buforze głębi, kręgi od kropel deszczu zaburzające odbicie.
* Kałuże: proceduralna maska w shaderze świata (ciemniejsze, bardziej lustrzane plamy).
* Cienie kontaktowe SSAO (10 próbek, promień w jednostkach świata).
* Bufor głębi jako tekstura (rozwiązywany z MSAA); broń/dłonie przez `glDepthRange` zamiast
  kasowania głębi.
* `r_cone()` — objętościowe stożki światła (latarnie, reflektory).
* `r_puff()` — miękkie kłęby pary i dymu z animowanym szumem.
* `g_cfg.ssr`, `g_cfg.ssao` — przełączniki jakości.

## 1.0.0 — wydzielenie z „KroniX: Rodzina”
* **gfx**: renderer OpenGL 3.3 core z własnym loaderem (bez bibliotek), HDR + MSAA + bloom,
  ACES, korekcja koloru, winieta, ziarno; oświetlenie per piksel (do 16 świateł punktowych),
  półsferyczny ambient, księżyc, mgła wykładnicza, mokre powierzchnie, woda, ogień, liście;
  szkielety (do 24 kości), poświaty addytywne, deszcz na GPU, portrety do tekstur, zrzuty BMP.
* **gfx/mesh**: matematyka 3D, budowniczy siatek (prostopadłościany fazowane, walce, sfery,
  czworokąty z UV świata), tablica tekstur 512x512.
* **gfx/kx_proc**: proceduralne tekstury — szum value/fBm/Worley (zawijany), relief, ziarno,
  napisy z atlasu SDF, składanie warstw dla GPU.
* **gfx/ui2d**: UI w wirtualnej rozdzielczości 1280x720, czcionki SDF (polskie znaki),
  zaokrąglone panele, cienie, gradienty, przycinanie, kody kolorów w tekście.
* **audio**: syntezator MML (fortepian, kontrabas, trąbka, saksofon, perkusja, smyczki,
  akordeon, szarpane, organy, wibrafon, sekcja dęta), akordy, swing, pogłos Freeverb,
  trzaski płyty; efekty syntetyzowane do buforów z wariantami; tło dźwiękowe miejsc
  (deszcz, ulica, port, gwar, biuro, kościół, hala); głos silnika pojazdu. Stereo 44,1 kHz.
* **platform**: Windows (okno, WGL 3.3, raw input, XInput, waveOut, pełny ekran, stały krok
  60 Hz + interpolacja, vsync) i Linux bez okna (testy, OSMesa, zrzuty `--shot`, `--wav`).
* **examples/demo**: minimalna gra na silniku.
