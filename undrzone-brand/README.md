# UNDRZONE: zestaw marki

Logo, ikony i kolory pod stronę **undrzone.com** (dawniej TrapBrain 0.6).

**Pomysł:** napis przecina „linia gruntu”. To, co jest nad nią, jest jasne, a dolna część liter schodzi pod ziemię i robi się fioletowa. Underground dosłownie.

## Co jest w folderze

| Plik | Do czego |
|---|---|
| `logo/undrzone-logo.svg` | **główne logo** na ciemne tło (nawigacja, stopka) |
| `logo/undrzone-logo-light.svg` | logo na jasne tło |
| `logo/undrzone-logo-white.svg`, `-black.svg` | wersje jednokolorowe (nadruki, grawer, zdjęcia) |
| `logo/undrzone-logo@2x.png`, `-light@2x.png` | logo w PNG, gdy coś nie przyjmuje SVG |
| `logo/undrzone-stacked.svg`, `-stacked-light.svg` | UNDR nad ZONE, do kwadratowych miejsc |
| `logo/undrzone-mark.svg` | sama ikona „U” na linii horyzontu |
| `favicon/*` | ikona w karcie przeglądarki, na iPhonie i Androidzie, `site.webmanifest` |
| `social/og-image.png` | obrazek, który pokazuje się po wklejeniu linku (1200×630) |
| `social/avatar-1080.png` | zdjęcie profilowe na Instagram i TikTok |
| `brand.css` | kolory, fonty i klasy do logo |
| `head-snippet.html` | gotowy kod do wklejenia w `<head>` |

## Jak podpiąć to pod stronę (3 kroki)

1. **Skopiuj folder** `undrzone-brand` do głównego folderu strony i zmień jego nazwę na `brand`.
2. **Wklej zawartość** `head-snippet.html` do sekcji `<head>` w każdym pliku HTML (np. w `index.html`).
3. **Podmień logo w nawigacji** na:
   ```html
   <a class="uz-brand" href="/"><img class="uz-logo" src="/brand/logo/undrzone-logo.svg" alt="UNDRZONE"></a>
   ```

Kolory są takie same jak w TrapBrain (`#07070b`, `#8b5cf6`, `#6c3bff`, `#a78bfa`), więc reszta strony zostaje bez zmian.

**Do zmiany przed startem:** w `head-snippet.html` popraw opis w `og:description`. Adresy `https://undrzone.com/...` zadziałają dopiero po kupieniu domeny i postawieniu na niej strony.

**Jeśli strona nie leży w głównym folderze domeny:** zamień ścieżki zaczynające się od `/brand/` na względne, np. `brand/`.

## Kolory

| Nazwa | Hex | Użycie |
|---|---|---|
| Noc | `#07070b` | tło |
| Powierzchnia | `#0d0d14` | sekcje |
| Karta | `#15151f` | karty, kafelki |
| Tekst | `#f0f0f5` | tekst, górna część logo |
| Szary | `#8e8e9a` | tekst pomocniczy |
| Fiolet | `#8b5cf6` | dolna część logo, akcenty |
| Głęboki fiolet | `#6c3bff` | przyciski, logo na jasnym tle |
| Jasny fiolet | `#a78bfa` | linki |

## Fonty

- **Unbounded** (600, 800, 900): nagłówki. Logo jest z niego zbudowane, z poprawioną literą E.
- **Inter**: tekst. Strona już go używa.

Oba są darmowe (licencja SIL Open Font License), także do użytku komercyjnego.

## Zasady logo

- **Nie rozciągaj** logo i nie zmieniaj jego proporcji. Skaluj tylko wysokością.
- **Minimalny rozmiar:** 16 px wysokości na ekranie. Mniej to już ikona „U”.
- **Pusta przestrzeń dookoła:** co najmniej wysokość litery.
- **Na jasnym tle** używaj wersji `-light`, na zdjęciach wersji jednokolorowej.
- **Nie przesuwaj linii cięcia.** Jest ustawiona tak, żeby nie rozcinała środkowej kreski litery E.

## Jak to zostało zrobione

Litery to ścieżki SVG, a nie tekst, więc logo wygląda tak samo wszędzie, nawet bez zainstalowanego fontu.
