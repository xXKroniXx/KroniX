#!/bin/sh
# KroniX: Rodzina - budowanie wersji na Maca NA MACU (dwuklik albo ./build_mac.command w Terminalu)
# Potrzebne jednorazowo: narzędzia Apple (kompilator). Skrypt sam poprosi o ich instalację.
cd "$(dirname "$0")" || exit 1
if ! xcode-select -p >/dev/null 2>&1; then
  echo "Brak kompilatora. Za chwilę pojawi się okno instalacji narzędzi Apple; po niej uruchom ten plik jeszcze raz."
  xcode-select --install
  exit 1
fi
python3 tools/maps.py && sh build.sh mac || { echo; echo "[!] Błąd budowania - przeczytaj komunikaty powyżej."; exit 1; }
echo; echo "Gotowe: build/KroniX Rodzina.app oraz KroniX_Rodzina_Mac.zip"
open build
