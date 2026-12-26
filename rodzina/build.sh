#!/bin/sh
# Buduje grę: KroniX_Rodzina.exe (Windows) oraz kronix_test (Linux, testy).
# Silnik KroniX Engine jest w ../engine (wspólny dla gier KroniX).
set -e
cd "$(dirname "$0")"
KX_ROOT=../engine
. "$KX_ROOT/kx_sources.sh"
mkdir -p build
python3 tools/embed.py build/story_data.c data/*.txt
python3 tools/pack.py build/assets.pak assets
SRC="$KX_SRC $KX_PAK src/sounds.c src/tex.c src/models.c src/goods.c src/furniture.c src/meble.c src/wnetrze.c src/human.c src/reka.c src/ruch.c src/weapons.c src/city.c src/town.c src/town_bld.c src/town_deco.c src/town_lot.c src/vehicle.c src/auta.c src/kokpit.c src/zamek.c src/domy.c src/wyrok.c src/auta_akcje.c src/zaloga.c src/stacja.c src/streetlife.c src/ludzie.c src/praca.c src/clock.c src/law.c src/patrol.c src/mission.c src/scena.c src/events.c src/bot.c src/garage.c src/story.c src/script.c src/world3d.c src/przejscie.c src/combat.c src/tycoon.c src/ui.c src/hud.c src/ikony.c src/ekwipunek.c src/plan.c src/game.c build/story_data.c"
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
  make -s -j"$JOBS" -f "$mk" all
  OBJS=$objs
}
if [ "$1" != "win" ]; then
  OSM=$(ls /usr/lib/x86_64-linux-gnu/libOSMesa.so* 2>/dev/null | head -1)
  compile o_linux gcc "$CFLAGS -g" $SRC $KX_PLAT_LINUX
  gcc $OBJS $OSM -lm -o build/kronix_test
fi
if [ "$1" != "linux" ] && command -v x86_64-w64-mingw32-gcc >/dev/null; then
  x86_64-w64-mingw32-windres res/kronix.rc -O coff -o build/kronix_res.o
  compile o_win x86_64-w64-mingw32-gcc "$CFLAGS" $SRC $KX_PLAT_WIN
  x86_64-w64-mingw32-gcc -mwindows -static $OBJS build/kronix_res.o $KX_LIBS_WIN -o build/KroniX_Rodzina.exe
  x86_64-w64-mingw32-strip build/KroniX_Rodzina.exe
  cp build/KroniX_Rodzina.exe KroniX_Rodzina.exe
fi
echo "OK"
