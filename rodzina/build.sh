#!/bin/sh
# Buduje grę: KroniX_Rodzina.exe (Windows) oraz kronix_test (Linux, testy). „sh build.sh mac” — KroniX_Rodzina_Mac.zip.
# Silnik KroniX Engine jest w ../engine (wspólny dla gier KroniX).
set -e
cd "$(dirname "$0")"
KX_ROOT=../engine
. "$KX_ROOT/kx_sources.sh"
mkdir -p build
python3 tools/embed.py build/story_data.c data/*.txt
python3 tools/pack.py build/assets.pak assets
SRC="$KX_SRC $KX_PAK src/sounds.c src/tex.c src/models.c src/goods.c src/furniture.c src/meble.c src/wnetrze.c src/human.c src/reka.c src/ruch.c src/weapons.c src/city.c src/town.c src/town_bld.c src/town_deco.c src/town_lot.c src/miasto.c src/lokale.c src/lokale_plan.c src/lokale_meble.c src/warsztat.c src/winda.c src/statek.c src/mieszkania.c src/obrazy.c src/lokale_ludzie.c src/lokale_dom.c src/lokale_akcje.c src/stroje.c src/ulica.c src/graty.c src/place.c src/molo.c src/tereny.c src/park.c src/trawa.c src/liscie.c src/kolej.c src/kolej_geo.c src/tramwaj.c src/tramwaj_ruch.c src/tramwaj_geo.c src/graf.c src/chodnik.c src/woda.c src/plywanie.c src/vehicle.c src/auta.c src/lamane.c src/sen.c src/pociski.c src/kokpit.c src/zamek.c src/domy.c src/wyrok.c src/auta_akcje.c src/zaloga.c src/stacja.c src/streetlife.c src/ludzie.c src/scenki.c src/praca.c src/clock.c src/law.c src/patrol.c src/mission.c src/scena.c src/ranni.c src/events.c src/bot.c src/garage.c src/story.c src/script.c src/world3d.c src/przejscie.c src/combat.c src/tycoon.c src/ui.c src/hud.c src/ikony.c src/ekwipunek.c src/plan.c src/game.c build/story_data.c"
CFLAGS="-O2 -std=c99 -Wall -Wno-format-truncation -Wno-parentheses -Wno-misleading-indentation -Isrc $KX_INC"
# Kompilacja przyrostowa i równoległa: osobne .o na plik, zależności od nagłówków pilnuje gcc -MMD.
JOBS=$(nproc 2>/dev/null || echo 4)
compile() { # compile KATALOG KOMPILATOR "FLAGI" PLIKI... -> build/KATALOG/*.o
  dir=build/$1; cc=$2; fl=$3; shift 3
  mkdir -p "$dir"
  mk="$dir/reguly.mk"; objs=""
  : > "$mk"
  for f in "$@"; do
    o="$dir/$(echo "$f" | tr '/' '_' | tr -d '.').o"
    objs="$objs $o"
    extra=""; case "$f" in *kx_pak.c) extra="build/assets.pak";; esac
    printf '%s: %s build.sh %s\n\t@%s %s -MMD -c %s -o %s\n-include %s\n' "$o" "$f" "$extra" "$cc" "$fl" "$f" "$o" "${o%.o}.d" >> "$mk"
  done
  printf 'all:%s\n' "$objs" >> "$mk"
  make -s $KX_MAKE -j"$JOBS" -f "$mk" all
  OBJS=$objs
}
if [ "$1" != "win" ] && [ "$1" != "mac" ] && [ "$1" != "atrapa" ]; then
  OSM=$(ls /usr/lib/x86_64-linux-gnu/libOSMesa.so* 2>/dev/null | head -1)
  compile o_linux gcc "$CFLAGS -g" $SRC $KX_PLAT_LINUX
  gcc $OBJS $OSM -lm -o build/kronix_test
fi
if [ "$1" != "linux" ] && [ "$1" != "mac" ] && [ "$1" != "atrapa" ] && command -v x86_64-w64-mingw32-gcc >/dev/null; then
  x86_64-w64-mingw32-windres res/kronix.rc -O coff -o build/kronix_res.o
  compile o_win x86_64-w64-mingw32-gcc "$CFLAGS" $SRC $KX_PLAT_WIN
  x86_64-w64-mingw32-gcc -mwindows -static $OBJS build/kronix_res.o $KX_LIBS_WIN -o build/KroniX_Rodzina.exe
  x86_64-w64-mingw32-strip build/KroniX_Rodzina.exe
  cp build/KroniX_Rodzina.exe KroniX_Rodzina.exe
fi
# Mac: na Macu zwykły clang, na innym systemie zig cc (zmienna ZIG albo pip install ziglang).
if [ "$1" = "mac" ]; then
  MF="$CFLAGS -DKX_APP_NAME='\"KroniX Rodzina\"' -DKX_APP_TITLE='\"KroniX: Rodzina\"'"
  if [ "$(uname)" = "Darwin" ]; then CA="clang -arch arm64 -mmacosx-version-min=11.0"; CI="clang -arch x86_64 -mmacosx-version-min=10.14"
  else Z=${ZIG:-"python3 -m ziglang"}; CA="$Z cc -target aarch64-macos.11.0 -fno-sanitize=undefined"; CI="$Z cc -target x86_64-macos.11.0 -fno-sanitize=undefined"; fi
  compile o_mac_arm "$CA" "$MF" $SRC $KX_PLAT_MAC; $CA $OBJS -o build/mac_arm64
  compile o_mac_intel "$CI" "$MF" $SRC $KX_PLAT_MAC; $CI $OBJS -o build/mac_x86_64
  python3 tools/mac_app.py build/mac_arm64 build/mac_x86_64 build/assets.pak KroniX_Rodzina_Mac.zip
fi
# Atrapa macOS: warstwa platform/macos.c uruchomiona na Linuksie (patrz engine/platform/macos_atrapa.c)
if [ "$1" = "atrapa" ]; then
  OSM=$(ls /usr/lib/x86_64-linux-gnu/libOSMesa.so* 2>/dev/null | head -1)
  compile o_linux gcc "$CFLAGS -g" $SRC; O1=$OBJS
  compile o_atrapa gcc "$CFLAGS -g -D_GNU_SOURCE -DKX_APP_NAME='\"KroniX Rodzina\"' -Ddlopen=atrapa_dlopen -Ddlsym=atrapa_dlsym -Ddlerror=atrapa_dlerror" $KX_PLAT_MAC
  O1="$O1 $OBJS"; compile o_atrapa2 gcc "$CFLAGS -g" $KX_ROOT/platform/macos_atrapa.c
  gcc $O1 $OBJS $OSM -lm -o build/kronix_mac_atrapa
fi
echo "OK"
