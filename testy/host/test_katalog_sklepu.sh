#!/bin/sh
# Katalog Sklepu w wydaniu k1-sklep (0.25.0, ADR 0094) na hoście, bez GitHuba: scripts/katalog-sklepu.py i
# scripts/wersje-aplikacji.py w kopii drzewa (tabele strefy/ udawane), katalogi pisze i czyta narzedzia/wydanie.
#   1. pierwszy katalog: plan, zloz, obraz do wysłania pod nazwą ze skrótem, drugi plan pusty, zloz bez zmian
#   2. nowa wersja aplikacji (tabela pakietów zmieniona → --nowa): wpis tej samej zgodności zastąpiony
#   3. nowa zgodność obrazu bazowego: wpis nowej zgodności + najwyżej dwa wcześniejsze, najstarszy wypada
#   4. warstwy dla innej zgodności niż drzewo — odmowa; Beta z nowszą wersją niż drzewo zostaje przy swojej
#   5. odbij: wpisy Głównej w katalogu Bety tylko nowsze i tylko tej samej zgodności
#   6. sprzataj: obraz bez wpisu w katalogach usuwany dopiero po 8 dniach, inne pliki wydania nietknięte
#   8. (0.28.0, ADR 0103) katalog angielski: aplikacja o jednej wersji — te same wpisy co w domyślnym; z osobną wersją
#      angielską — jej obraz, jedna wersja i suma obu tabel, obraz pod nazwą aplikacji; plan i odbij dla języka
#   7. scripts/robot-aplikacje.sh z udawanym odswiez-strefe.py: sama migawka → nic; nowy pakiet → nowa wersja, gałąź,
#      tytuł, VERSION nietknięte; błąd tabeli → Issue, tabela i wersja bez zmian
# Użycie: sh testy/host/test_katalog_sklepu.sh WYDANIE KATALOG_ROBOCZY (Makefile: host-test_katalog_sklepu).
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
K1_WYDANIE=$(cd "$(dirname "${1:?WYDANIE}")" && pwd)/$(basename "$1")
T=${2:?KATALOG_ROBOCZY}
rm -rf "$T" && mkdir -p "$T" && T=$(cd "$T" && pwd)
export K1_WYDANIE
unset K1_KLUCZ_PODPISU
BLEDY=0 N=0
ok() { N=$((N + 1)); }
zle() { N=$((N + 1)); BLEDY=$((BLEDY + 1)); echo "test_katalog_sklepu: BŁĄD: $*"; }
rowne() { if [ "$1" = "$2" ]; then ok; else zle "$3: jest „$1”, miało być „$2”"; fi; }

# A copy of the tree with only what the scripts read: the zone table, the base and application tables.
D=$T/drzewo
mkdir -p "$D/scripts" "$D/strefy" "$D/src/wspolne" "$T/wynik"
for s in katalog-sklepu.py wersje-aplikacji.py aplikacje-sklepu.py zgodnosc-bazy.py; do cp "$REPO/scripts/$s" "$D/scripts/"; done
cp "$REPO/src/wspolne/k1_uslugi.h" "$D/src/wspolne/"
printf 'libc6 2.41-12\nlibgtk-3-0t64 3.24.49-3\n' > "$D/strefy/baza.txt"
printf 'discord-zaleznosc 1.0-1\n' > "$D/strefy/discord.txt"
printf '# test\ndiscord 1.0.0 0 x\n' > "$D/strefy/sklep.txt"
KS="python3 -I $D/scripts/katalog-sklepu.py"
WA="python3 -I $D/scripts/wersje-aplikacji.py"
$WA --nowa discord 1.0.0 >/dev/null
$WA --sprawdz >/dev/null && ok || zle "wersje-aplikacji --sprawdz po --nowa"

# "Builds" the layer: the base's compatibility and a valid image line (1000 data blocks, tree after them) whose hash starts with $1.
buduj() {
    python3 -I "$D/scripts/zgodnosc-bazy.py" > "$T/wynik/strefa-baza.zgodnosc"
    printf '%016x%048x 1000 4136960 0\n' "$1" 0 > "$T/wynik/k1-sklep-discord.img.linia"
    : > "$T/wynik/k1-sklep-discord.img"
}
# The catalog's entries as "nr wersja" per line, and the field of entry $2 (1-based) of catalog $1.
wpisy() { "$K1_WYDANIE" pokaz-sklep "$1" | awk -F'\t' '$1 == "wpis" { print $2, $3 }' | tr '\n' ';'; }
pole() { "$K1_WYDANIE" pokaz-sklep "$1" | awk -F'\t' -v n="$2" -v p="$3" '$1 == "wpis" && ++i == n { print $p }'; }
galaz() { "$K1_WYDANIE" pokaz-sklep "$1" | awk -F'\t' '$1 == "katalog" { print $4 }'; }

# --- 1. first catalog ---
rowne "$($KS plan "$T/brak.bin")" discord "plan bez katalogu"
buduj 1
WYSLIJ=$($KS zloz glowna "$T/brak.bin" "$T/wynik" 1766000000 "$T/g1.bin" 2>/dev/null)
rowne "$WYSLIJ" "$T/wynik/k1-sklep-discord.img k1-sklep-discord-0000000000000001.img" "obraz do wysłania"
rowne "$(wpisy "$T/g1.bin")" "7 1.0.0;" "pierwszy katalog"
rowne "$(galaz "$T/g1.bin")" glowna "gałąź katalogu"
rowne "$(pole "$T/g1.bin" 1 5)" "$(cat "$T/wynik/strefa-baza.zgodnosc")" "zgodność we wpisie"
rowne "$($KS plan "$T/g1.bin")" "" "plan po katalogu"
rowne "$($KS zloz glowna "$T/g1.bin" "$T/wynik" 1766000100 "$T/g1b.bin" 2>/dev/null)" "" "drugi zloz bez obrazów"
rowne "$(wpisy "$T/g1b.bin")" "7 1.0.0;" "drugi zloz bez zmian wpisów"

# --- 2. new application version ---
printf 'discord-zaleznosc 1.0-2\n' > "$D/strefy/discord.txt"
$WA --sprawdz >/dev/null 2>&1 && zle "tabela zmieniona bez nowej wersji przyjęta" || ok
rowne "$($WA --nowa discord)" "discord 1.0.1" "--nowa podnosi PATCH"
$WA --sprawdz >/dev/null && ok || zle "--sprawdz po nowej wersji"
rowne "$($KS plan "$T/g1.bin")" discord "plan po nowej wersji"
buduj 2
$KS zloz glowna "$T/g1.bin" "$T/wynik" 1766000200 "$T/g2.bin" >/dev/null 2>&1
rowne "$(wpisy "$T/g2.bin")" "7 1.0.1;" "nowa wersja zastępuje wpis tej samej zgodności"
case $(pole "$T/g2.bin" 1 6) in 0000000000000002000000000000000000000000000000000000000000000000\ *) ok ;;
*) zle "linia nowego obrazu" ;; esac

# --- 3. new base compatibility: the earlier entries stay for K1 that has not updated yet ---
P=$T/g2.bin
for i in 3 4 5; do
    echo "pakiet-$i 1" >> "$D/strefy/baza.txt"
    rowne "$($KS plan "$P")" discord "plan po nowej zgodności $i"
    buduj "$i"
    $KS zloz glowna "$P" "$T/wynik" "$((1766000000 + i * 100))" "$T/g$i.bin" >/dev/null 2>&1
    P=$T/g$i.bin
done
rowne "$(wpisy "$T/g3.bin")" "7 1.0.1;7 1.0.1;" "nowa zgodność: dwa wpisy"
rowne "$(wpisy "$T/g5.bin")" "7 1.0.1;7 1.0.1;7 1.0.1;" "najwyżej dwie wcześniejsze zgodności"
rowne "$(pole "$T/g5.bin" 1 5)" "$(cat "$T/wynik/strefa-baza.zgodnosc")" "najnowsza zgodność pierwsza"
"$K1_WYDANIE" pokaz-sklep "$T/g5.bin" | grep -q "$(pole "$T/g2.bin" 1 5)" && zle "najstarsza zgodność została" || ok
"$K1_WYDANIE" pokaz-sklep "$T/g5.bin" | grep -q "$(pole "$T/g3.bin" 1 5)" && ok || zle "wcześniejsza zgodność wypadła"

# --- 4. refusals ---
echo 0000000000000000000000000000000000000000000000000000000000000000 > "$T/wynik/strefa-baza.zgodnosc"
$KS zloz glowna "$T/g5.bin" "$T/wynik" 1766001000 "$T/zle.bin" >/dev/null 2>&1 && zle "warstwy innej zgodności przyjęte" || ok
[ -e "$T/zle.bin" ] && zle "katalog z warstw innej zgodności" || ok
$WA --nowa discord 1.0.3 >/dev/null
buduj 6
$KS zloz beta "$T/g5.bin" "$T/wynik" 1766001100 "$T/b1.bin" >/dev/null 2>&1
rowne "$(pole "$T/b1.bin" 1 3)" 1.0.3 "Beta: nowsza wersja"
rowne "$(galaz "$T/b1.bin")" beta "gałąź katalogu Bety"
$WA --nowa discord 1.0.2 >/dev/null
rowne "$($KS plan "$T/b1.bin")" "" "Beta z wersją nowszą niż drzewo: nic do budowy"
$KS zloz beta "$T/b1.bin" "$T/wynik" 1766001200 "$T/b2.bin" >/dev/null 2>&1
rowne "$(pole "$T/b2.bin" 1 3)" 1.0.3 "Beta nie cofa wersji"
$KS plan "$T/g1.bin" "x" >/dev/null 2>&1 && zle "złe argumenty przyjęte" || ok
$KS zloz obie "$T/g1.bin" "$T/wynik" 1 "$T/x.bin" >/dev/null 2>&1 && zle "zła gałąź przyjęta" || ok

# --- 5. odbij: Main's entries into Beta's catalog ---
Z=$(cat "$T/wynik/strefa-baza.zgodnosc")
$WA --nowa discord 1.0.4 >/dev/null
buduj 7
$KS zloz glowna "$T/g5.bin" "$T/wynik" 1766001300 "$T/g7.bin" >/dev/null 2>&1
$KS odbij "$T/b2.bin" "$T/g7.bin" "$Z" 1766001400 "$T/b3.bin" 2>/dev/null
rowne "$(pole "$T/b3.bin" 1 3)" 1.0.4 "odbij: nowsza wersja Głównej"
rowne "$(galaz "$T/b3.bin")" beta "odbij pisze katalog Bety"
rowne "$(pole "$T/b3.bin" 1 6)" "$(pole "$T/g7.bin" 1 6)" "odbij: obraz Głównej"
$KS odbij "$T/b3.bin" "$T/g5.bin" "$Z" 1766001500 "$T/b4.bin" 2>/dev/null
[ -e "$T/b4.bin" ] && zle "odbij starszej wersji Głównej" || ok
$KS odbij "$T/b2.bin" "$T/g7.bin" 1111111111111111111111111111111111111111111111111111111111111111 1766001600 "$T/b5.bin" 2>/dev/null
[ -e "$T/b5.bin" ] && zle "odbij innej zgodności" || ok
$KS odbij "$T/brak-bety.bin" "$T/g7.bin" "$Z" 1766001700 "$T/b6.bin" 2>/dev/null
rowne "$(wpisy "$T/b6.bin")" "7 1.0.4;" "odbij bez katalogu Bety"

# --- 6. sprzataj (g7 and b3 name images 7, 4 and 3: an old state entry of a named image goes) ---
H() { printf 'k1-sklep-discord-%016x.img' "$1"; }
printf '%s\n' "$(H 7)" "$(H 6)" "$(H 1)" "$(H 2)" "$(H 3)" "$(H 5)" k1-sklep2.bin k1-sklep2-beta.bin k1-sklep-odstawione.txt \
    "k1-sklep-discord.img" > "$T/zasoby"
printf '%s %s\n' "$(H 2)" 1765000000 "$(H 3)" 1765000000 "$(H 5)" 1766001000 "zly wiersz" x > "$T/stan"
$KS sprzataj 1766002000 "$T/stan" "$T/zasoby" "$T/usun" "$T/stan2" "$T/g7.bin" "$T/b3.bin" "$T/brak.bin"
rowne "$(cat "$T/usun")" "$(H 2)" "sprzataj: usuwa obraz bez wpisu od ponad 8 dni"
rowne "$(grep -v '^#' "$T/stan2" | tr '\n' ';')" "$(H 1) 1766002000;$(H 5) 1766001000;$(H 6) 1766002000;" \
    "sprzataj: nowy stan (obrazy bez wpisu, od kiedy)"
grep -vx "$(H 2)" "$T/zasoby" > "$T/zasoby2"
$KS sprzataj 1766002000 "$T/stan2" "$T/zasoby2" "$T/usun2" "$T/stan3" "$T/g7.bin" "$T/b3.bin" "$T/brak.bin"
rowne "$(tr '\n' ';' < "$T/stan3")" "$(tr '\n' ';' < "$T/stan2")" "sprzataj: czyta własny stan z nagłówkiem bez zmian"
: > "$T/puste"
$KS sprzataj 1766002000 "$T/brak-stanu" "$T/puste" "$T/usun3" "$T/stan4" "$T/g7.bin"
[ -s "$T/stan4" ] && [ ! -s "$T/usun3" ] && ok "sprzataj: nic do sprzątania — stan nie jest pusty (GitHub nie przyjmuje pustego pliku)" \
    || zle "sprzataj: pusty stan"

# --- 7. robot-aplikacje.sh: a fake refresh writes what ROBOT_TEST says (snapshot line, new package, error) ---
cp "$REPO/scripts/robot-aplikacje.sh" "$D/scripts/"
cat > "$D/scripts/odswiez-strefe.py" <<'EOF'
import os, sys
if sys.argv[1:] == ["--aplikacje"]:
    print("discord")
    sys.exit(0)
t, bledy = os.environ["ROBOT_TEST"], sys.argv[sys.argv.index("--bledy-aplikacji") + 1]
if t == "blad":
    open(bledy, "a").write("discord\tbrak zależności\n")
else:
    wiersze = open("strefy/discord.txt").read().splitlines(True)
    open("strefy/discord.txt", "w").write("# migawka nowa\n" + "".join(w for w in wiersze if not w.startswith("#"))
                                          + ("nowy-pakiet 1\n" if t == "pakiet" else ""))
EOF
echo 0.25.0 > "$D/VERSION"
ROB() { (cd "$D" && GITHUB_OUTPUT='' ROBOT_TEST=$1 bash scripts/robot-aplikacje.sh 2>/dev/null); }
cp "$D/strefy/discord.txt" "$T/discord.przed"
W=$($WA | cut -d' ' -f3)
rowne "$(ROB migawka | grep '^co=')" "co=nic" "robot aplikacji: sama migawka"
cmp -s "$D/strefy/discord.txt" "$T/discord.przed" && ok || zle "robot aplikacji: tabela po samej migawce zmieniona"
OUT=$(ROB pakiet)
printf '%s\n' "$OUT" | grep -qx 'co=zmiana' && ok || zle "robot aplikacji: nowy pakiet bez zmiany"
NW=$($WA | cut -d' ' -f3)
[ "$NW" != "$W" ] && ok || zle "robot aplikacji: bez nowej wersji"
printf '%s\n' "$OUT" | grep -qx "galaz=robot/aplikacje-discord-$NW" && ok || zle "robot aplikacji: gałąź"
printf '%s\n' "$OUT" | grep -qx "tytul=Robot Store: discord $NW" && ok || zle "robot aplikacji: tytuł"
grep -q "discord $NW.*security fixes" "$D/build/robot-aplikacje-opis-en.md" && grep -q "discord $NW.*poprawki" "$D/build/robot-aplikacje-opis.md" \
    && ok || zle "robot aplikacji: opis PR-a w obu językach"
$WA --sprawdz >/dev/null && ok || zle "robot aplikacji: strefy/sklep.txt zgodna z tabelą"
rowne "$(cat "$D/VERSION")" 0.25.0 "robot aplikacji nie zmienia VERSION"
cp "$D/strefy/discord.txt" "$T/discord.przed"
OUT=$(ROB blad)
printf '%s\n' "$OUT" | grep -qx 'aplikacje_blad=1' && ok || zle "robot aplikacji: błąd bez Issue"
grep -q 'brak zależności' "$D/build/robot-aplikacje.md" && ok || zle "robot aplikacji: treść Issue"
cmp -s "$D/strefy/discord.txt" "$T/discord.przed" && ok || zle "robot aplikacji: tabela po błędzie zmieniona"
rowne "$($WA | cut -d' ' -f3)" "$NW" "robot aplikacji: wersja po błędzie bez zmian"

# --- 8. the English catalog ---
buduj 8
$KS zloz glowna "$T/g7.bin" "$T/wynik" 1766003000 "$T/g8.bin" >/dev/null 2>&1
rowne "$($KS plan "$T/brak.bin" en)" "" "en: aplikacja o jednej wersji — nic do budowy"
$KS zloz glowna "$T/brak.bin" "$T/wynik" 1766003000 "$T/g8-en.bin" en "$T/g8.bin" >/dev/null 2>&1
W_() { "$K1_WYDANIE" pokaz-sklep "$1" | grep '^wpis'; }
rowne "$(W_ "$T/g8-en.bin")" "$(W_ "$T/g8.bin")" "en: te same wpisy (też wcześniejszych zgodności)"
printf 'discord-angielski 1.0-1\n' > "$D/strefy/discord-en.txt"
$WA --sprawdz >/dev/null 2>&1 && zle "en: druga tabela bez nowej wersji przyjęta" || ok
NW=$($WA --nowa discord-en)
rowne "$($WA --nowa discord-en)" "$NW" "en: druga tabela tej samej zmiany nie podnosi wersji drugi raz"
$WA --sprawdz >/dev/null && ok || zle "en: --sprawdz po nowej wersji"
rowne "$($KS plan "$T/g8.bin")$($KS plan "$T/g8-en.bin" en)" "discorddiscord-en" "en: plan obu języków"
buduj 9
printf '%016x%048x 1000 4136960 0\n' 10 0 > "$T/wynik/k1-sklep-discord-en.img.linia"
: > "$T/wynik/k1-sklep-discord-en.img"
$KS zloz glowna "$T/g8.bin" "$T/wynik" 1766003100 "$T/g9.bin" >/dev/null 2>&1
rowne "$($KS zloz glowna "$T/g8-en.bin" "$T/wynik" 1766003100 "$T/g9-en.bin" en "$T/g9.bin" 2>/dev/null)" \
    "$T/wynik/k1-sklep-discord-en.img k1-sklep-discord-000000000000000a.img" "en: obraz angielski pod nazwą aplikacji"
rowne "$(pole "$T/g9-en.bin" 1 3)" "$(pole "$T/g9.bin" 1 3)" "en: jedna wersja obu języków"
[ "$(pole "$T/g9-en.bin" 1 6)" != "$(pole "$T/g9.bin" 1 6)" ] && ok || zle "en: obraz ten sam co domyślny"
rowne "$($KS plan "$T/g9-en.bin" en)" "" "en: plan po katalogu"
$KS odbij "$T/b3.bin" "$T/g9-en.bin" "$(cat "$T/wynik/strefa-baza.zgodnosc")" 1766003200 "$T/b9-en.bin" 2>/dev/null
rowne "$(pole "$T/b9-en.bin" 1 6)" "$(pole "$T/g9-en.bin" 1 6)" "en: odbij bierze angielski obraz Głównej"
$KS zloz glowna "$T/g8.bin" "$T/wynik" 1 "$T/x.bin" pl "$T/g9.bin" >/dev/null 2>&1 && zle "zły język przyjęty" || ok

echo "test_katalog_sklepu: $((N - BLEDY))/$N"
[ "$BLEDY" -eq 0 ]
