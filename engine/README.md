# KroniX Engine

Wspólny silnik gier KroniX — czyste C99, OpenGL 3.3, zero zewnętrznych bibliotek.
Jedna gra = jeden plik `.exe` na Windows i jedna aplikacja `.app` na Maca. Silnik rozwijamy z każdą kolejną grą:
to, co nowa gra wymyśli i co da się użyć ponownie, trafia tutaj (patrz `CHANGELOG.md`).

Gry na silniku: **KroniX: Rodzina** (`../rodzina`) — FPP + tycoon mafii, Chicago 1932–34.

## Moduły

| Katalog | Co zawiera | Nagłówek |
|---|---|---|
| `kx.h`, `core/` | kontrakt platforma ↔ gra, akcje wejścia, stan myszy, `Input`, UTF-8 | `kx.h` |
| `gfx/` | renderer (HDR, bloom, MSAA, światła, cienie słońca, niebo z chmurami, mgła, deszcz, poświaty, szkielety), matematyka, siatki | `render.h` |
| `gfx/kx_stream.*` | strumieniowanie dużych map: kwartały szczegółowe przy graczu, LOD w oddali | `kx_stream.h` |
| `gfx/kx_proc.*` | proceduralne tekstury: szum, relief, napisy, tablica warstw | `kx_proc.h` |
| `gfx/ui2d.c`, `font_data.*` | UI 2D, czcionki SDF z polskimi znakami | `render.h` (`d2_*`) |
| `gfx/kx_ui.*` | animowany interfejs: panele, klawisze, mierniki, przejścia | `kx_ui.h` (`kxu_*`) |
| `gfx/kx_weather.*` | pogoda i słońce z daty i godziny, wilgoć, kałuże, śnieg | `kx_weather.h` |
| `anim/` | klipy animacji, mieszanie póz, stopy na ziemi, szmaciana lalka | `kx_anim.h`, `kx_ragdoll.h` |
| `core/kx_pak.*`, `gfx/kx_img.*` | pliki wbudowane w `.exe`, zdjęcia JPG, zlib | `kx_pak.h`, `kx_img.h` |
| `phys/` | bryły sztywne i pojazdy | `kx_phys.h` |
| `core/kx_nav.*`, `core/kx_coll.*`, `core/kx_prof.*` | szukanie drogi, kolizje, profiler | — |
| `third_party/` | stb_image (domena publiczna / MIT) | — |
| `audio/` | syntezator muzyki (MML), efekty, tło dźwiękowe, pogłos, silnik auta | `kx_audio.h` |
| `platform/` | `win32.c` (Windows), `macos.c` (Mac: Cocoa z czystego C, bez SDK), `headless.c` (testy na Linuksie, OSMesa), `macos_atrapa.c` (sprawdzanie `macos.c` na Linuksie) | — |
| `tools/` | `make_fonts.py` — generator atlasu czcionek SDF | — |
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
KxVehicle t = {0}; /* mocowania kół, promień, sprężyna k/c, silnik, hamulce, mu, biegi */
int auto_ = kxv_create(v3(12, 0.4f, 8), 0, v3(1.05f, 0.25f, 0.42f), 1400, &t);
kxv(auto_)->throttle = 1; kxv(auto_)->steerIn = 0.3f;
kxp_step(1.0f / 60);
M4 m = kxp_matrix(kxv(auto_)->body);    /* do rysowania nadwozia */
```

Postać to kinematyczna kula: `kxp_push_sphere(środek, r, prędkość, masa)` przepycha lekkie
bryły i zwraca wektor, o który trzeba cofnąć postać (np. gdy wpadła na auto).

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

## Zasady rozwoju

* Kod silnika nie zna żadnej gry: zero odwołań do fabuły, map czy nazw postaci.
* Nowe API → wpis w `CHANGELOG.md` i podbicie `KX_VERSION` w `kx.h` (+ `VERSION`).
* Zmiana łamiąca zgodność → podbicie wersji głównej; stare gry przypinamy do tagu.
