# KroniX Engine

Wspólny silnik gier KroniX — czyste C99, OpenGL 3.3, zero zewnętrznych bibliotek.
Jedna gra = jeden plik `.exe` na Windows i jedna aplikacja `.app` na Maca. Silnik rozwijamy z każdą kolejną grą:
to, co nowa gra wymyśli i co da się użyć ponownie, trafia tutaj (patrz `CHANGELOG.md`).

Gry na silniku: **KroniX: Rodzina** (`../rodzina`) — FPP + tycoon mafii, Chicago 1932–34.

## Moduły

| Katalog | Co zawiera | Nagłówek |
|---|---|---|
| `kx.h`, `core/` | kontrakt platforma ↔ gra, akcje wejścia, stan myszy, `Input`, UTF-8 | `kx.h` |
| `gfx/` | renderer (HDR, bloom, MSAA, światła, cienie słońca, niebo z chmurami, mgła, deszcz, poświaty, szkielety), matematyka, siatki z otworami i przewodami, trawa | `render.h` |
| `gfx/kx_stream.*` | strumieniowanie dużych map: kwartały szczegółowe przy graczu, LOD w oddali | `kx_stream.h` |
| `gfx/kx_world.*` | świat na kilka kilometrów: komórki na 2–4 poziomach szczegółu, bez dziur i skoków | `kx_world.h` (`kxwd_*`) |
| `gfx/kx_road.*` | ulice jako krzywe z przekrojem: siatka, skrzyżowania z wysepkami, szyny w jezdni, linie, pasy ruchu, „co jest w tym punkcie” | `kx_road.h` (`kxr_*`) |
| `gfx/kx_walk.*` | piesi na sieci ulic: chodniki, narożniki, przejścia, trasa i spacer wokół kwartału | `kx_walk.h` (`kxwk_*`) |
| `gfx/kx_plan.*` | plan miasta rysowany z ulic, z nazwami; także pod minimapę | `kx_plan.h` (`kxpl_*`) |
| `gfx/kx_proc.*` | proceduralne tekstury: szum, relief, napisy, tablica warstw | `kx_proc.h` |
| `gfx/ui2d.c`, `font_data.*` | UI 2D, czcionki SDF z polskimi znakami | `render.h` (`d2_*`) |
| `gfx/kx_ui.*` | animowany interfejs: panele, klawisze, mierniki, przejścia | `kx_ui.h` (`kxu_*`) |
| `gfx/kx_weather.*` | pogoda i słońce z daty i godziny, wilgoć, kałuże, śnieg | `kx_weather.h` |
| `gfx/kx_water.*` | rzeki, stawy, jeziora: fale, nurt, przybój, widok spod wody | `kx_water.h` (`kxwa_*`), `r_water` |
| `gfx/kx_director.*` | reżyser kamery: ujęcia rozmów i wstawek | `kx_director.h` (`kxd_*`) |
| `gfx/kx_minimap.*`, `gfx/kx_trail.*` | minimapa, ślady na ziemi | `kx_minimap.h`, `kx_trail.h` |
| `anim/` | klipy animacji, mieszanie póz, stopy na ziemi, szmaciana lalka | `kx_anim.h`, `kx_ragdoll.h` |
| `anim/kx_skel.*` | szkielet człowieka: zakresy ruchu palców i nadgarstków, chwyt, który staje na powierzchni przedmiotu, ręka z naturalnym łokciem | `kx_skel.h` |
| `anim/kx_board.*`, `kx_head.*`, `kx_hands.*` | wsiadanie do pojazdu, głowa kierowcy, dłonie z widoku oczu | `kx_board.h`, `kx_head.h`, `kx_hands.h` |
| `anim/kx_face.*` | żywa twarz: nastroje, mowa, mruganie, wzrok, zmarszczki, rumieniec | `kx_face.h` (`kxf_*`), `r_face*` w `render.h` |
| `core/kx_pak.*`, `gfx/kx_img.*` | pliki wbudowane w `.exe`, zdjęcia JPG, zlib | `kx_pak.h`, `kx_img.h` |
| `phys/` | bryły sztywne, pojazdy z napędem, wyporność, liny | `kx_phys.h`, `kx_rope.h` |
| `phys/kx_bullet.*`, `gfx/kx_ray.*` | pociski z prawdziwym lotem: przebijanie, rykoszety, wyprzedzanie celu; promień po dokładnie tych trójkątach, które widać | `kx_bullet.h` (`kxbl_*`), `kx_ray.h` (`kxtris_*`), `kxs_ray`, `kxp_ray`, `r_decal` |
| `core/kx_stage.*` | scenki w otwartym świecie: role, kolejki kroków, znaki między aktorami, dobór według godziny i warunków | `kx_stage.h` (`kxst_*`) |
| `core/kx_rail.*` | kolej: osie, składy z rozkładem, stacje, drzwi, zajętość torów | `kx_rail.h` (`kxrl_*`) |
| `gfx/kx_house.*` | piętro domu z prawdziwymi pokojami: plan, siatka, kolizje, światło i ustawianie mebli z ziarna | `kx_house.h` (`kxho_*`) |
| `gfx/kx_batch.*` | wiele gotowych modeli sklejonych w jedną siatkę w ułamku milisekundy (umeblowany pokój) | `kx_batch.h` (`kxbt_*`) |
| `gfx/render_pokoj.h` | wnętrza w tym samym świecie co ulica: światło z okien i lamp, w środku nie pada | `r_room*` w `render.h` |
| `gfx/kx_bc.*` | kompresja tekstur BC3/BC5 przy starcie, na wszystkich rdzeniach | `kx_bc.h` (`kx_bc*`) |
| `core/kx_jobs.*` | praca na wielu rdzeniach: `kx_parallel` | `kx_jobs.h` |
| `gfx/kx_leaf.*` | liście: lecą z drzew, leżą, podrywa je wiatr, auto i krok | `kx_leaf.h` (`kxlf_*`) |
| `gfx/kx_wear.*` | szafa: ubrania w osobnych częściach, składanie zestawów, poły na nogach, wykrywanie prześwitów i dziur | `kx_wear.h` (`kxwe_*`), `r_drape` |
| `core/kx_level.*` | podłogi, schody i ściany na wielu poziomach, także ruchome (wagony, windy) | `kx_level.h` (`kxlv_*`) |
| `core/kx_nav.*`, `core/kx_coll.*`, `core/kx_prof.*` | szukanie drogi, kolizje, profiler | — |
| `third_party/` | stb_image (domena publiczna / MIT) | — |
| `audio/` | syntezator muzyki (MML), efekty, tło dźwiękowe, pogłos, silnik auta, opony, deszcz, brzeg wody | `kx_audio.h`, `kx_motor.h` |
| `platform/` | `win32.c` (Windows), `macos.c` (Mac: Cocoa z czystego C, bez SDK), `headless.c` (testy na Linuksie, OSMesa), `macos_atrapa.c` (sprawdzanie `macos.c` na Linuksie) | — |
| `tools/` | `make_fonts.py` — generator atlasu czcionek SDF; `cloth/` — układanie ubrań na postaciach przed wydaniem gry | `tools/cloth/kx_cloth.py` |
| `examples/demo/` | minimalna gra: od tego zaczynasz nowy projekt | — |

## Nowa gra w 5 krokach

1. Skopiuj `examples/demo` do nowego katalogu obok `engine/` (np. `../mojagra`).
2. W `build.sh` ustaw `KX_ROOT=../engine` i dołącz `. "$KX_ROOT/kx_sources.sh"`.
3. Zaimplementuj w grze cztery funkcje z `kx.h`:
   * `kx_game_init(argc, argv)` — tekstury (`kxp_*`), modele (`mb_*` + `gm_upload`), dźwięk,
   * `kx_game_frame()` — logika w stałym kroku 60 Hz (zacznij od `input_update()`),
   * `kx_game_draw()` — `r_frame_begin` → światła → `r_draw` → `r_frame_end`, potem UI `d2_*`,
   * `kx_game_look()` — obrót kamery myszą w każdej klatce ekranu (płynność przy 144 Hz).
4. Dźwięk: `kx_audio_tracks(utwory)`, `kx_audio_sfx(efekty, generator)`, `audio_init()`.
5. `./build.sh` → `build/demo` (Linux) i `.exe` (Windows, mingw-w64).

## Kontrakt platforma ↔ gra

* Platforma wypełnia `g_btn_raw[]` (stały zestaw akcji `BTN_*`), `g_mouse_dx/dy`, `g_mouse_x/y`
  (w przestrzeni UI 1280×720), woła `kx_game_frame()` 60 razy na sekundę i `kx_game_draw()` raz
  na klatkę ekranu, ustawiając `g_alpha` (położenie klatki między krokami — do interpolacji).
* Gra ustawia `g_want_mouse_capture` (tryb FPP), `g_quit`, `g_fullscreen_toggle`.
* `g_render == 0` oznacza tryb testowy bez obrazu — gra ma wtedy pomijać wywołania GL.

## Wydajność i narzędzia
* F3 — nakładka profilera (FPS, czasy CPU/GPU, wywołania rysowania, skala renderu).
* `KX_BENCH=1 ./gra --render --script test.txt` — pomiar czasów sekcji bez okna.
* Dynamiczna rozdzielczość (`g_cfg.dynres`) obniża skalę renderu, gdy GPU nie wyrabia 60 FPS;
  górną granicę ustawia `r_set_quality_scale()` z presetu jakości.
* Automatyczna jakość: co klatkę wołaj `r_auto_level(poziom, 0, 3)`; gdy zwróci inny poziom, przełącz preset
  (`g_cfg.tier`, `texLow`, `shadows`, `detail`, skala renderu).
* Duże siatki budowane w trakcie gry: `gm_stream_prepare(b, od, porcja)` aż wynik przekroczy liczbę wierzchołków, potem
  `gm_stream_upload()` w następnej klatce i rysowanie przez `r_draw_cut`.
* Cienie: rysuj świat w `RSH_STATIC` i `RSH_FAR`, ruchome rzeczy w `RSH_DYN`; po przebudowie świata `r_shadow_dirty(zestaw)` (0 = plener, 1 i 2 = pokoje; zestaw wybiera `REnv.interior`).
* Kwartały/obiekty przed rysowaniem: `r_visible_box/r_visible_sphere`, `r_fog_far()`.

## Fizyka (phys/kx_phys.h)

Bryły sztywne i pojazdy. Gra podaje świat statyczny (funkcje wysokości podłoża i ścian
z siatki oraz opcjonalnie `KxColl` z rekwizytami), potem tworzy bryły i woła `kxp_step(dt)`
raz na krok logiki (podkroki są w środku).

```c
KxPhysWorld *w = kxp_world();
w->gravity = v3(0, -5.16f, 0);          /* 9,81 m/s² w jednostkach gry */
w->ground = moja_wysokosc; w->solid = moja_sciana; w->coll = kolizje; w->collMask = KXC_CAR;
int skrzynia = kxp_box(v3(10, 0.3f, 4), v3(0.27f, 0.27f, 0.27f), 30, 0);  /* masa w kg */
KxVehicle t = {0}; /* mocowania kół (mount), promień (wheelR), sprężyna k/c, stabilizator, skręt */
KxCarSpec s = {.torque = 450, .rpmIdle = 500, .rpmPeak = 1700, .rpmMax = 3900, .ngears = 3, .ratio = {2.55f, 1.5f, 1},
               .reverse = 3.1f, .final = 4.1f, .vmax = 14, .mu = 0.8f, .shift = 0.46f, .driven = 2};
kxv_tune(&t, &s, 1400, 5.16f, 1.9f);    /* silnik, skrzynia i hamulce z danych auta; 1 jednostka = 1,9 m */
int auto_ = kxv_create(v3(12, 0.4f, 8), 0, v3(1.05f, 0.25f, 0.42f), 1400, &t);
kxv(auto_)->throttle = 1; kxv(auto_)->steerIn = 0.3f;
kxp_step(1.0f / 60);
M4 m = kxp_matrix(kxv(auto_)->body);    /* do rysowania nadwozia */
float y = kxv_wheel_y(kxv(auto_), 0);     /* do rysowania koła: jego środek w układzie nadwozia, opona zawsze na ziemi */
```

Postać to kinematyczna kula: `kxp_push_sphere(środek, r, prędkość, masa)` przepycha lekkie
bryły i zwraca wektor, o który trzeba cofnąć postać (np. gdy wpadła na auto).

Woda w fizyce: ustaw `w->water` (wysokość lustra i nurt, np. z `kxwa_h` i `kxwa_flow`). `KxBody.buoy` to wyporność w ciężarach
(poniżej 1 tonie), `trim` przechyla ku przodowi, `wet` mówi, jaka część bryły jest pod wodą.

## Woda (gfx/kx_water.h)

```c
kxwa_build(kafle, szer, wys, 0, 0);       /* raz: rodzaj, poziom, nurt i łagodność brzegu każdego kafla */
kxwa_update(1.0f / 60, wiatr, dx, dz);    /* co krok logiki */
r_water(czas_od_kroku);                   /* w rysowaniu świata, po zwykłych siatkach */
float y = kxwa_h(x, z);                   /* ta sama fala, którą widać: łodzie, pływacy, auta */
```

## Szukanie drogi (core/kx_nav.h)

`kxn_grid_step(solid, ctx, sx, sz, gx, gz, &nx, &nz)` — następny kafel najkrótszej drogi (okno 49×49, bez alokacji);
`kxn_graph_dist(...)` — odległości po sieci ulic od punktu na odcinku: auto na każdym skrzyżowaniu wybiera
odcinek o najmniejszej sumie długości i odległości.

## Kolizje (core/kx_coll.h)

```c
KxColl *c = kxc_create(szer, wys);
kxc_circle(c, x, z, 0.12f, KXC_SOLID);            // latarnia
kxc_box(c, x, z, 0.5f, 0.14f, yaw, KXC_SOLID);    // ławka (połówki wymiarów, obrót jak m4_roty)
kxc_resolve(c, &px, &pz, 0.25f, KXC_SOLID);       // po ruchu postaci
```

## Renderer w skrócie

```c
RCam cam = {pozycja, yaw, pitch, fov};
REnv env = {niebo, ambient, księżyc, mgła, mokro, deszcz, ...};
r_frame_begin(&cam, &env);
r_light(x, y, z, r, g, b, promień);  ... r_lights_commit();   // wybiera 16 najbliższych
r_draw(&siatka, &macierz, 0);           r_draw_bones(...) dla postaci
r_glow(...); r_glow_flush(); r_rain(0.5f);
r_grade(nasycenie, ciepło, winieta, błysk);
r_frame_end();                          // HDR → bloom → ACES → ekran
d2_begin(); d2_text(FONT_SERIF, 32, x, y, "Tekst", kolor); d2_end();
```

Budowniczy siatek: `mb_box`, `mb_rbox` (fazowany), `mb_cyl`/`mb_cyl_x`/`mb_cyl_z`, `mb_sphere`,
`mb_quad`/`mb_quad_world`, `mb_arch_z` (łuk), `mb_beam` (belka między dwoma punktami),
`mb_append_tf` (wklejanie z macierzą). Kolor i warstwa ustawiane przez `mb_paint(kolor, warstwa)`.

Wierzchołek ma kolor (alfa = emisja), warstwę tekstury, kość i flagi (`VF_ALPHATEST`,
`VF_UNLIT`, `VF_NOFOG`, `VF_WATER`, `VF_FOLIAGE`, `VF_FIRE`). Kanał alfa tekstury = połysk.

## Testy bez okna

```sh
cd examples/demo && ./build.sh
./build/demo --render --shot 90 zrzut.bmp   # klatka 90 do pliku
./build/demo --wav demo 10 muzyka.wav        # 10 s muzyki do WAV
```

Zmienne środowiskowe dla testów i diagnostyki:

| Zmienna | Co robi |
|---|---|
| `KX_BENCH=cpu` / `gpu` | pomiar czasu sekcji (bez kosztu karty / każdy etap osobno) |
| `KX_GLCHECK=1` | sprawdza każde rysowanie (`glValidateProgram`, bufor, `glGetError`) |
| `KX_DUMP_SHADERS=katalog` | zapisuje shadery, np. do `glslangValidator` |
| `KX_DRAWALL=1` | rysuje każdą klatkę testu |
| `KX_WAV=plik.wav` | zapisuje cały dźwięk z przebiegu testu |
| `KX_DUMP_LAYER=n` | zrzuca warstwę tekstury |
| `KX_NOMIRROR=1`, `KX_NOGPUTIMER=1` | wyłącza lusterko / licznik czasu karty |

## Zasady rozwoju

* Kod silnika nie zna żadnej gry: zero odwołań do fabuły, map czy nazw postaci.
* Nowe API → wpis w `CHANGELOG.md` i podbicie `KX_VERSION` w `kx.h` (+ `VERSION`).
* Zmiana łamiąca zgodność → podbicie wersji głównej; stare gry przypinamy do tagu.
