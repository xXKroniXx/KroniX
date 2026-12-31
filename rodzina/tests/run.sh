#!/bin/sh
# Testy: walidacja danych, losowe przejścia całej fabuły (N ziaren na scenariusz) i symulacja Księgi.
# Scenariusze są niezależne, więc idą równolegle — po jednym procesie na rdzeń.
# Użycie: tests/run.sh [N=5]
cd "$(dirname "$0")/.." || exit 1
N=${1:-5}
./build.sh linux >/dev/null || exit 1
ROOT=$PWD
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
cp build/kronix_test "$TMP/"
"$TMP/kronix_test" --validate || exit 1
# build_windows.bat ma własną listę plików: musi obejmować wszystko, co buduje build.sh
for f in $(grep '^SRC=' build.sh | tr ' "' '\n\n' | grep '^src/'); do
  grep -qF "src\\$(basename "$f")" build_windows.bat || { echo "BRAK w build_windows.bat: $f"; exit 1; }
done
J=$(nproc 2>/dev/null || echo 2)

one() { # scenariusz ziarno — każdy przebieg ma własny katalog (własny zapis gry)
  d="$TMP/$1.$2"; mkdir -p "$d"; cd "$d" || exit 1
  if [ "$1" = ksiega ]; then ../kronix_test --seed "$2" --simtycoon 300 >out 2>&1
  else timeout 120 ../kronix_test --seed "$2" --script "$ROOT/tests/$1.txt" --frames 400000 >out 2>&1; fi
  echo "$?" >rc
}
k=0
for t in tests/*.txt; do
  for i in $(seq 1 "$N"); do
    one "$(basename "$t" .txt)" "$i" &
    k=$((k + 1)); [ $((k % J)) -eq 0 ] && wait
  done
done
for i in 1 2 3; do one ksiega "$i" & done
( "${CC:-gcc}" -std=gnu99 -O2 -w -I ../engine/core -o "$TMP/tory" tests/silnik/tory.c ../engine/core/kx_rail.c -lm && "$TMP/tory" 1800 >"$TMP/tory.out" 2>&1 ) &
# każde piętro każdego domu w mieście: da się wszędzie dojść, a silnik rysuje dokładnie te pokoje, które widać
( mkdir -p "$TMP/plany" && cd "$TMP/plany" && printf 'debug free\ndebug warp chicago 2113 655 1\nwait 10\ndebug lokal plany\ndebug drogi\nwait 2\nquit\n' >s.txt && timeout 300 ../kronix_test --seed 1 --script s.txt --frames 400 >out 2>&1 ) &
# przegląd stawów potrzebuje wczytanych postaci, więc idzie z rysowaniem (malutki obraz)
( mkdir -p "$TMP/stawy" && cd "$TMP/stawy" && timeout 120 ../kronix_test --render --size 64 36 --script "$ROOT/tests/obraz/stawy.txt" --frames 400 >out 2>&1 ) &
# ludzie w fotelach wszystkich aut: nic nie przechodzi przez deskę, drzwi, kierownicę ani kanapę
for g in 0 1 2 3; do
  ( mkdir -p "$TMP/kabina.$g" && cd "$TMP/kabina.$g" && { cat "$ROOT/tests/obraz/kabina.txt"; for t in $(seq "$g" 4 19); do echo "debug kabina $t"; done; echo quit; } >s.txt &&
    timeout 120 ../kronix_test --render --size 64 36 --script s.txt >out 2>&1 ) &
done
wait
# obraz na każdym poziomie jakości: woda, trawa, deszcz nocą, ulica i kabina bez czarnych i wypalonych plam
for q in 0 1 2 3; do
  ( mkdir -p "$TMP/obraz.$q" && cd "$TMP/obraz.$q" && { sed "s/JAKOSC/$q/; s/^\[[0-9]*$q[0-9]*\] //; /^\[/d" "$ROOT/tests/obraz/obraz.txt"; echo quit; } >s.txt && timeout 200 ../kronix_test --render --size 240 135 --script s.txt >out 2>&1 ) &
done
wait
# ubrania warstwami i stroje szyte w całości (calosc): piętnaście póz, sześć stron, każda budowa ciała osobno; spod wierzchniej części nic nie wychodzi, nigdzie nie ma dziury, a każdy losowy zestaw da się złożyć
for b in m0 m1 m2 d calosc; do
  ( mkdir -p "$TMP/ubrania.$b" && cd "$TMP/ubrania.$b" && { sed "s/BUDOWA/$b/" "$ROOT/tests/obraz/ubrania.txt"; [ "$b" = m0 ] && echo "expect stroje 0"; echo quit; } >s.txt &&
    LP_NUM_THREADS=1 timeout 300 ../kronix_test --render --size 160 90 --script s.txt --frames 4000 >out 2>&1 ) &
done
wait
wait
# ruch uliczny i piesi w trzech dzielnicach i w parku: nikt nie jedzie na czerwonym, nie chodzi po jezdni ani nie wchodzi w ścianę i fontannę
for p in "1842 1396" "1250 1012" "1700 2323" "1130 822"; do
  ( d="$TMP/ruch.${p% *}"; mkdir -p "$d" && cd "$d" && { cat "$ROOT/tests/miasto/ruch.txt"; echo "debug warp chicago $p 1"; echo "wait 5"; echo "debug ruch 1"; echo "wait 2405"; echo "debug ruch 0"; echo quit; } >s.txt &&
    KX_PEDDBG=1 timeout 120 ../kronix_test --script s.txt --frames 100000 >out 2>&1 ) &
done
# bieg i jazda przez miasto: nikt i żadne auto nie znika ani nie zjawia się na oczach gracza
for p in pieszo autem; do
  ( d="$TMP/skoki.$p"; mkdir -p "$d" && cd "$d" && KX_SKOKI=1 timeout 200 ../kronix_test --seed 1 --script "$ROOT/tests/miasto/skoki_$p.txt" --frames 400000 >out 2>&1 ) &
done
wait

bad=0
for t in tests/*.txt; do
  n=$(basename "$t" .txt); ok=0
  for i in $(seq 1 "$N"); do
    d="$TMP/$n.$i"
    if [ "$(cat "$d/rc")" = 0 ] && grep -q "OK  " "$d/out" && ! grep -qE "BŁĄD|UWAGA" "$d/out"; then ok=$((ok + 1))
    else echo "  $n, ziarno $i: rc=$(cat "$d/rc")"; grep -E "BŁĄD|UWAGA" "$d/out" | head -5; fi
  done
  echo "$n: ukończono $ok/$N"; [ "$ok" = "$N" ] || bad=1
done
if grep -q "OK   stawy" "$TMP/stawy/out"; then echo "stawy: $(sed -n 's/^\[stawy\] //p' "$TMP/stawy/out" | tail -1)"; else echo "stawy: BŁĄD"; grep "ŹLE" "$TMP/stawy/out" | head -8; bad=1; fi
zle=$(cat "$TMP"/ubrania.*/out | grep -c "ŹLE\|nie da się\|BŁĄD"); ile=$(cat "$TMP"/ubrania.*/out | sed -n 's/^\[przeswity\] zestawów: \([0-9]*\),.*/\1/p' | awk '{ s += $1 } END { print s + 0 }')
echo "ubrania: $zle prześwitów i dziur w $ile zestawach"; [ "$zle" = 0 ] && [ "$ile" -ge 100 ] && grep -q "OK   stroje" "$TMP/ubrania.m0/out" || { bad=1; cat "$TMP"/ubrania.*/out | grep "ŹLE\|nie da się\|BŁĄD" | head -8; }
zle=$(cat "$TMP"/kabina.*/out | grep -c "ŹLE"); typy=$(cat "$TMP"/kabina.*/out | grep -c "^\[kabina\] prze")
echo "kabiny: $zle przenikań w $typy autach"; [ "$zle" = 0 ] && [ "$typy" = 20 ] || { bad=1; cat "$TMP"/kabina.*/out | grep "ŹLE" | head -8; }
zle=$(cat "$TMP"/obraz.*/out | grep -c "^\[obraz\] ŹLE"); ile=$(cat "$TMP"/obraz.*/out | grep -c "^\[obraz\]")
echo "obraz: $zle zepsutych ujęć z $ile"; [ "$zle" = 0 ] && [ "$ile" = 24 ] || { bad=1; grep "^\[obraz\] ŹLE" "$TMP"/obraz.*/out | sed 's/.*obraz\.\(.\).out:/jakość \1 /' | head -8; }
if grep -hiE "^(shader|link) .*error" "$TMP"/stawy/out "$TMP"/kabina.*/out "$TMP"/obraz.*/out | sort -u | grep .; then echo "shadery: BŁĄD"; bad=1; fi
for d in "$TMP"/ruch.*; do
  r=$(sed -n 's/^\[ruch\] .*wjazdów na skrzyżowania \([0-9]*\), na czerwonym \([0-9]*\), bez zatrzymania na STOP \([0-9]*\), stłuczek \([0-9]*\).*/\1 \2 \3 \4/p' "$d/out" | tail -1)
  l=$(sed -n 's/^piesi: .*jezdnia \([0-9.]*\)% mur \([0-9.]*\)%.*/\1 \2/p' "$d/out" | tail -1)
  echo "$r $l" | awk -v n="${d##*.}" '{ printf "ruch przy x=%s: %d wjazdów, %d na czerwonym, %d bez STOP, %d stłuczek; piesi na jezdni %s%%, w murze %s%%\n", n, $1, $2, $3, $4, $5, $6; exit !(NF == 6 && $1 > 10 && $2 == 0 && $3 <= 1 && $4 <= 2 && $5 < 0.3 && $6 < 0.3) }' || { echo "ruch: BŁĄD (x=${d##*.})"; bad=1; }
done
p=$(sed -n 's/^plany: \([0-9]*\) pi.*zlych \([0-9]*\)$/\1 \2/p' "$TMP/plany/out"); w=$(sed -n 's/^widocznosc: \([0-9]*\) promieni, pominietych pokoi \([0-9]*\),.*/\1 \2/p' "$TMP/plany/out")
echo "$p $w" | awk '{ printf "wnętrza: %d pięter, %d złych planów; %d promieni wzroku, %d pominiętych pokoi\n", $1, $2, $3, $4; exit !(NF == 4 && $1 > 10000 && $2 == 0 && $3 > 100000 && $4 == 0) }' || { echo "wnętrza: BŁĄD"; bad=1; }
grep "^tory" "$TMP/tory.out"; grep -q "^tory: OK" "$TMP/tory.out" || bad=1
for p in pieszo autem; do # pierwsze klatki po przeniesieniu na miejsce testu się nie liczą
  awk -v p="$p" '/^skoki ludzi/ { r++ } /^skok / { for (i = 1; i < NF; i++) if ($i == "t") { t = $(i + 1) + 0; if (!t0) t0 = t; if (t > t0 + 20) { n++; if (n < 4) print } } } END { printf "skoki (%s): %d zniknięć i pojawień na oczach gracza\n", p, n; exit !(r > 1 && !n) }' "$TMP/skoki.$p/out" || { echo "skoki ($p): BŁĄD"; bad=1; }
done
grep "drogi: .*zachodzi" "$TMP/plany/out"; grep -q "drogi: 0 miejsc.*; 0 odcink" "$TMP/plany/out" || { echo "drogi: BŁĄD (ulice wcinają się w siebie)"; bad=1; }
grep "^okna ponad sufitem" "$TMP/plany/out"; grep -q "^okna ponad sufitem: 0 " "$TMP/plany/out" || { echo "okna: BŁĄD (widać przez nie niebo)"; bad=1; }
echo "zakończenia: $(cat "$TMP"/final_*/out | sed -n 's/.*zakończenie: //p' | sort | uniq -c | tr -s ' \n' ' ')"
for i in 1 2 3; do grep "^koniec" "$TMP/ksiega.$i/out"; done
exit $bad
