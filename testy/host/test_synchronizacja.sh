#!/bin/sh
# Robot i synchronizacja gałęzi (0.22.0 krok 7, ADR 0090, D6) na hoście, bez sieci i GitHuba:
#   1. scripts/scal-galezie.py — VERSION (większy z obu) i CHANGELOG.md (wpisy Głównej, robota i „BETA” po kolei
#      numerów, różne MINOR-y, zmiana starszego wpisu po jednej stronie); NEGATYWNE: zły numer, powtórzony wpis,
#      różne wpisy tej samej wersji, usunięty wpis, znaczniki konfliktu, zmieniony wstęp po obu stronach
#   2. scripts/synchronizuj-bete.sh — gałąź robocza od origin/beta + merge origin/main w kopii repozytorium:
#      już aktualna, czyste scalenie, konflikty VERSION i CHANGELOG (wpisy robota i BETA, Beta w 0.23.x);
#      NEGATYWNE: konflikt w kodzie zatrzymuje bez commita, brudne drzewo, zakazana gałąź main/beta, brak beta
#   3. scripts/beta-rowna-glownej.sh — kiedy robot przepisuje ogłoszenie Bety (po otwarciu, po ruchach main, po
#      wyrzuceniu Z2, po przeniesieniu D4); NEGATYWNE: Beta ma zmiany w kodzie albo w jadro/wersja.env, Beta ma
#      nowszą wersję (0.23.0), brak gałęzi beta
#   4. scripts/robot.sh — bierze następny numer z scripts/nastepna-wersja.sh w kopii repo z udawanymi tagami
#      (k1-v0.22.2 na beta → robot bierze 0.22.3; Beta w 0.23.0 → robot zostaje w 0.22.N; PATCH 255 → błąd); od 0.25.0
#      (ADR 0094) tabela aplikacji ze Sklepu i jej wersja zmieniają się tylko z nową zgodnością obrazu bazowego
#   5. .github/workflows/robot.yml — lista dozwolonych plików T8 bez zmian, wykluczenie prerelease przy 7 dniach,
#      wydanie na-bete tylko po wydaniu Głównym (nie w próbie) z beta-rowna-glownej.sh
# Użycie: sh testy/host/test_synchronizacja.sh KATALOG_ROBOCZY (Makefile: host-test_synchronizacja).
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
T=${1:?KATALOG_ROBOCZY}
rm -rf "$T" && mkdir -p "$T" && T=$(cd "$T" && pwd)
BLEDY=0 N=0
ok() { N=$((N + 1)); }
zle() { N=$((N + 1)); BLEDY=$((BLEDY + 1)); echo "test_synchronizacja: BŁĄD: $*"; }
rowne() { if [ "$1" = "$2" ]; then ok; else zle "$3: jest „$1”, miało być „$2”"; fi; }

SCAL="python3 -I $REPO/scripts/scal-galezie.py"

# --- 1. scal-galezie.py ---
mkdir -p "$T/scal"
printf '0.22.3\n' > "$T/scal/va"; printf '0.22.4\n' > "$T/scal/vb"
$SCAL version "$T/scal/va" "$T/scal/vb" "$T/scal/vout"
rowne "$(cat "$T/scal/vout")" 0.22.4 "version: większy z 0.22.3 i 0.22.4"
printf '0.23.0\n' > "$T/scal/va"
$SCAL version "$T/scal/va" "$T/scal/vb" "$T/scal/vout"
rowne "$(cat "$T/scal/vout")" 0.23.0 "version: Beta w nowszym MINOR 0.23.0 > 0.22.4"
printf '0.22.256\n' > "$T/scal/vz"
$SCAL version "$T/scal/vz" "$T/scal/vb" "$T/scal/vout" 2>/dev/null && zle "version: 0.22.256 przyjęte" || ok
printf '0.22\n' > "$T/scal/vz"
$SCAL version "$T/scal/vz" "$T/scal/vb" "$T/scal/vout" 2>/dev/null && zle "version: 0.22 przyjęte" || ok
printf '<<<<<<< HEAD\n0.22.3\n=======\n0.22.4\n>>>>>>> main\n' > "$T/scal/vz"
$SCAL version "$T/scal/vz" "$T/scal/vb" "$T/scal/vout" 2>/dev/null && zle "version: znaczniki konfliktu przyjęte" || ok

cat > "$T/scal/c-baza" <<'EOF'
# Historia zmian

## [0.22.0] — 2026-12-13

Opis w K1: Gałąź Beta.
EOF
cat > "$T/scal/c-beta" <<'EOF'
# Historia zmian

## [0.22.3] BETA — 2026-12-16

Opis w K1: Nowa funkcja Bety.

## [0.22.1] BETA — 2026-12-14

Opis w K1: Pierwsza Beta.

## [0.22.0] — 2026-12-13

Opis w K1: Gałąź Beta.
EOF
cat > "$T/scal/c-main" <<'EOF'
# Historia zmian

## [0.22.4] — 2026-12-17

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047).

## [0.22.2] — 2026-12-15

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047).

## [0.22.0] — 2026-12-13

Opis w K1: Gałąź Beta.
EOF
$SCAL changelog --baza "$T/scal/c-baza" "$T/scal/c-beta" "$T/scal/c-main" "$T/scal/c-out"
KOLEJ=$(sed -n 's/^## \[\([0-9.]*\)\].*/\1/p' "$T/scal/c-out" | tr '\n' ' ')
rowne "$KOLEJ" "0.22.4 0.22.3 0.22.2 0.22.1 0.22.0 " "changelog: wpisy obu gałęzi po kolei numerów"
grep -q '## \[0.22.3\] BETA — 2026-12-16' "$T/scal/c-out" && ok || zle "changelog: nagłówek BETA zginął"
grep -q '<!-- k1: poprawki -->' "$T/scal/c-out" && ok || zle "changelog: znacznik robota zginął"
python3 -I "$REPO/scripts/opisy-wersji.py" --sprawdz "$T/scal/c-out" >/dev/null && ok || zle "changelog: opisy-wersji --sprawdz"

# starszy wpis poprawiony tylko po jednej stronie — przyjmowany
sed 's/Gałąź Beta\./Gałąź Beta (poprawiony opis)./' "$T/scal/c-main" > "$T/scal/c-main2"
$SCAL changelog --baza "$T/scal/c-baza" "$T/scal/c-beta" "$T/scal/c-main2" "$T/scal/c-out2"
grep -q 'poprawiony opis' "$T/scal/c-out2" && ok || zle "changelog: poprawka starszego wpisu po jednej stronie"

# NEGATYWNE: różne wpisy tej samej wersji (0.22.3 na obu stronach inaczej)
cat > "$T/scal/c-kolizja" <<'EOF'
# Historia zmian

## [0.22.3] — 2026-12-16

Opis w K1: Inny wpis 0.22.3.

## [0.22.0] — 2026-12-13

Opis w K1: Gałąź Beta.
EOF
$SCAL changelog --baza "$T/scal/c-baza" "$T/scal/c-beta" "$T/scal/c-kolizja" "$T/scal/c-bad" 2>/dev/null \
    && zle "changelog: różne wpisy tej samej wersji przyjęte" || ok

# NEGATYWNE: usunięty wpis z bazy
cat > "$T/scal/c-usun" <<'EOF'
# Historia zmian

## [0.22.5] — 2026-12-18

Opis w K1: Bez 0.22.0.
EOF
$SCAL changelog --baza "$T/scal/c-baza" "$T/scal/c-beta" "$T/scal/c-usun" "$T/scal/c-bad" 2>/dev/null \
    && zle "changelog: usunięty wpis z bazy przyjęty" || ok

# NEGATYWNE: zmieniony wstęp po obu stronach
sed 's/# Historia zmian/# Historia A/' "$T/scal/c-beta" > "$T/scal/c-wa"
sed 's/# Historia zmian/# Historia B/' "$T/scal/c-main" > "$T/scal/c-wb"
$SCAL changelog --baza "$T/scal/c-baza" "$T/scal/c-wa" "$T/scal/c-wb" "$T/scal/c-bad" 2>/dev/null \
    && zle "changelog: konflikt wstępu przyjęty" || ok

# --- 2. synchronizuj-bete.sh ---
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
export GIT_AUTHOR_NAME=k1 GIT_AUTHOR_EMAIL=k1@test GIT_COMMITTER_NAME=k1 GIT_COMMITTER_EMAIL=k1@test
git init -q --bare "$T/zdalne.git"
git init -q -b main "$T/praca"
mkdir -p "$T/praca/scripts" "$T/praca/src"
cp "$REPO/scripts/synchronizuj-bete.sh" "$REPO/scripts/scal-galezie.py" "$REPO/scripts/beta-rowna-glownej.sh" \
   "$REPO/scripts/nastepna-wersja.sh" "$T/praca/scripts/"
g() { git -C "$T/praca" "$@"; }
g remote add origin "$T/zdalne.git"
echo "0.22.0" > "$T/praca/VERSION"
cp "$T/scal/c-baza" "$T/praca/CHANGELOG.md"
echo "int a = 1;" > "$T/praca/src/a.c"
g add -A && g commit -q -m "base 0.22.0"
g push -q origin main

# NEGATYWNE: brak gałęzi beta w zdalnym
sh "$T/praca/scripts/synchronizuj-bete.sh" agent/test 2>/dev/null && zle "sync: brak beta powinien być błędem" || ok
# NEGATYWNE: zakazane nazwy main i beta
g checkout -q -b beta && g push -q origin beta
sh "$T/praca/scripts/synchronizuj-bete.sh" main 2>/dev/null && zle "sync: nazwa main przyjęta" || ok
sh "$T/praca/scripts/synchronizuj-bete.sh" beta 2>/dev/null && zle "sync: nazwa beta przyjęta" || ok

# Już aktualna względem main
sh "$T/praca/scripts/synchronizuj-bete.sh" agent/s0 >/dev/null
rowne "$(g branch --show-current)" agent/s0 "sync: już aktualna — właściwa gałąź"

# Ruch na main (robot 0.22.2) i ruch na beta (0.22.1 BETA i 0.22.3 BETA + kod): konflikty VERSION i CHANGELOG
g checkout -q beta
cp "$T/scal/c-beta" "$T/praca/CHANGELOG.md"
echo "0.22.3" > "$T/praca/VERSION"
echo "int beta_funkcja = 1;" > "$T/praca/src/beta.c"
g add -A && g commit -q -m "beta 0.22.3"
g push -q origin beta

g checkout -q main
cp "$T/scal/c-main" "$T/praca/CHANGELOG.md"
echo "0.22.4" > "$T/praca/VERSION"
echo "int robot_zmiana = 1;" > "$T/praca/src/main.c"
g add -A && g commit -q -m "robot 0.22.4"
g push -q origin main

sh "$T/praca/scripts/synchronizuj-bete.sh" agent/s1 >/dev/null
rowne "$(g branch --show-current)" agent/s1 "sync: na nowej gałęzi roboczej"
rowne "$(cat "$T/praca/VERSION")" 0.22.4 "sync: VERSION po konflikcie = 0.22.4"
KOLEJ=$(sed -n 's/^## \[\([0-9.]*\)\].*/\1/p' "$T/praca/CHANGELOG.md" | tr '\n' ' ')
rowne "$KOLEJ" "0.22.4 0.22.3 0.22.2 0.22.1 0.22.0 " "sync: CHANGELOG po konflikcie po kolei numerów"
[ -f "$T/praca/src/beta.c" ] && [ -f "$T/praca/src/main.c" ] && ok || zle "sync: zginął plik jednej z gałęzi"
[ -z "$(g status --porcelain)" ] && ok || zle "sync: drzewo po scaleniu nie jest czyste"

# Beta już w nowszym MINOR 0.23.0, main idzie na 0.22.5 (robot)
g checkout -q beta
cat > "$T/praca/CHANGELOG.md" <<'EOF'
# Historia zmian

## [0.23.0] BETA — 2026-12-19

Opis w K1: Nowy temat w Becie.

## [0.22.3] BETA — 2026-12-16

Opis w K1: Nowa funkcja Bety.

## [0.22.1] BETA — 2026-12-14

Opis w K1: Pierwsza Beta.

## [0.22.0] — 2026-12-13

Opis w K1: Gałąź Beta.
EOF
echo "0.23.0" > "$T/praca/VERSION"
g add -A && g commit -q -m "beta 0.23.0"
g push -q origin beta

sh "$T/praca/scripts/synchronizuj-bete.sh" agent/s2 >/dev/null
rowne "$(cat "$T/praca/VERSION")" 0.23.0 "sync: Beta w 0.23.0 > main 0.22.4"
KOLEJ=$(sed -n 's/^## \[\([0-9.]*\)\].*/\1/p' "$T/praca/CHANGELOG.md" | tr '\n' ' ')
rowne "$KOLEJ" "0.23.0 0.22.4 0.22.3 0.22.2 0.22.1 0.22.0 " "sync: 0.23.0 BETA nad 0.22.4"

# NEGATYWNE: brudne drzewo robocze
echo "x" >> "$T/praca/src/a.c"
sh "$T/praca/scripts/synchronizuj-bete.sh" agent/brudne 2>/dev/null && zle "sync: brudne drzewo przyjęte" || ok
g checkout -q -- src/a.c

# NEGATYWNE: konflikt w kodzie (src/a.c) — zatrzymuje bez commita, wypisuje plik
g checkout -q beta && echo "int a = 2;" > "$T/praca/src/a.c" && g commit -qam "beta a=2" && g push -q origin beta
g checkout -q main && echo "int a = 3;" > "$T/praca/src/a.c" && g commit -qam "main a=3" && g push -q origin main
if sh "$T/praca/scripts/synchronizuj-bete.sh" agent/konflikt >"$T/k.out" 2>&1; then
    zle "sync: konflikt w src/a.c miał się zatrzymać"
else
    grep -q 'src/a.c' "$T/k.out" && [ -f "$T/praca/.git/MERGE_HEAD" ] && ok || zle "sync: brak src/a.c albo MERGE_HEAD"
fi
g merge --abort

# --- 3. beta-rowna-glownej.sh ---
git init -q -b main "$T/brg"
mkdir -p "$T/brg/scripts" "$T/brg/src" "$T/brg/jadro"
cp "$REPO/scripts/beta-rowna-glownej.sh" "$T/brg/scripts/"
b() { git -C "$T/brg" "$@"; }
brg() { sh "$T/brg/scripts/beta-rowna-glownej.sh" "$@"; }
echo "0.22.0" > "$T/brg/VERSION"; cp "$T/scal/c-baza" "$T/brg/CHANGELOG.md"
echo "int x;" > "$T/brg/src/x.c"; echo "K1_JADRO_WERSJA=7.3.1" > "$T/brg/jadro/wersja.env"
b add -A && b commit -q -m "0.22.0"
M0=$(b rev-parse HEAD)

# brak gałęzi beta → 1
brg "$M0" 0.22.1 beta && zle "brg: brak beta miał dać 1" || ok
# zaraz po otwarciu Bety (beta == main) → 0
b branch beta "$M0"
brg "$M0" 0.22.1 beta && ok || zle "brg: beta == main"
# main poszedł naprzód (robot / D5), beta wciąż na M0 → 0
echo "K1_JADRO_WERSJA=7.3.2" > "$T/brg/jadro/wersja.env"; echo "0.22.1" > "$T/brg/VERSION"
b commit -qam "robot 0.22.1"
M1=$(b rev-parse HEAD)
brg "$M1" 0.22.2 beta && ok || zle "brg: main poszedł naprzód, beta bez własnych zmian"
# Beta ma zmianę w kodzie → 1
b checkout -q beta && echo "int y;" > "$T/brg/src/y.c" && b add src/y.c && echo "0.22.3" > "$T/brg/VERSION" && b commit -qam "beta code"
brg "$M1" 0.22.4 beta && zle "brg: Beta ze zmianą w kodzie miała dać 1" || ok
# Przeniesienie do Głównej (squash) — drzewo main == drzewo beta poza VERSION/CHANGELOG → 0
b checkout -q main && echo "int y;" > "$T/brg/src/y.c" && b add src/y.c && echo "0.22.4" > "$T/brg/VERSION" && b commit -qam "przeniesienie 0.22.4"
M2=$(b rev-parse HEAD)
brg "$M2" 0.22.5 beta && ok || zle "brg: zaraz po przeniesieniu (squash)"
# Beta zmienia samo jadro/wersja.env → 1 (nie wolno nadpisać!)
b checkout -q beta && echo "K1_JADRO_WERSJA=7.4.0" > "$T/brg/jadro/wersja.env" && echo "0.22.5" > "$T/brg/VERSION" && b commit -qam "beta jadro"
brg "$M2" 0.22.6 beta && zle "brg: Beta ze zmianą jądra miała dać 1" || ok
# Wyrzucenie Bety (Z2: kod main + merge -s ours starej Bety + VERSION/CHANGELOG powrotu) → 0, także po kolejnym robocie
b checkout -q -B beta "$M2"
b merge -q -s ours --no-edit HEAD@{1}
echo "0.22.6" > "$T/brg/VERSION"; echo "# powrót" >> "$T/brg/CHANGELOG.md"
b commit -qam "wydanie powrotu 0.22.6"
brg "$M2" 0.22.7 beta && ok || zle "brg: po wyrzuceniu Bety (Z2)"
b checkout -q main && echo "K1_JADRO_WERSJA=7.3.3" > "$T/brg/jadro/wersja.env" && echo "0.22.7" > "$T/brg/VERSION" && b commit -qam "robot 0.22.7"
M3=$(b rev-parse HEAD)
brg "$M3" 0.22.8 beta && ok || zle "brg: po wyrzuceniu Bety i kolejnym robocie"
# Beta w 0.23.0 (sama zmiana VERSION) — robot 0.22.8 nie jest nowszy → 1
b checkout -q beta && echo "0.23.0" > "$T/brg/VERSION" && b commit -qam "beta 0.23.0"
brg "$M3" 0.22.8 beta && zle "brg: 0.22.8 <= 0.23.0 miało dać 1" || ok

# --- 4. robot.sh w kopii repo z udawanymi tagami ---
git init -q --bare "$T/rob-zdalne.git"
git init -q -b main "$T/rob"
mkdir -p "$T/rob/scripts" "$T/rob/jadro" "$T/rob/strefy" "$T/rob/src/wspolne"
for s in robot.sh nastepna-wersja.sh zgodnosc-bazy.py wersje-aplikacji.py aplikacje-sklepu.py; do cp "$REPO/scripts/$s" "$T/rob/scripts/"; done
cp "$REPO/src/wspolne/k1_uslugi.h" "$T/rob/src/wspolne/"
cat > "$T/rob/jadro/wersja.env" <<'EOF'
K1_JADRO_WERSJA=7.3.5
K1_JADRO_SHA256=0000000000000000000000000000000000000000000000000000000000000000
K1_JADRO_URL=https://example.invalid
K1_MIKROKOD_WERSJA=3.20260925.1~deb13u1
EOF
printf 'pkg1 1.0\n' > "$T/rob/strefy/baza.txt"
printf 'firefox-esr 140.1\n' > "$T/rob/strefy/przegladarka.txt"
printf 'libnss3 3.110\n' > "$T/rob/strefy/discord.txt"
printf 'discord 1.0.0 0 x\n' > "$T/rob/strefy/sklep.txt"
(cd "$T/rob" && python3 -I scripts/wersje-aplikacji.py --nowa discord 1.0.0 >/dev/null)
echo "0.22.0" > "$T/rob/VERSION"
cp "$T/scal/c-baza" "$T/rob/CHANGELOG.md"
# A fake refresh: the browser always gets a new Firefox, the application a new package; ROBOT_TEST_BAZA=1 — also a new
# package of the base (a new compatibility, ADR 0073)
cat > "$T/rob/scripts/odswiez-strefe.py" <<'EOF'
import os, sys
if "--aplikacje" in sys.argv:
    print("discord")
    sys.exit(0)
if "--mikrokod" in sys.argv: # ROBOT_TEST_MIKROKOD: a newer package, or an error of its source
    m = os.environ.get("ROBOT_TEST_MIKROKOD", "")
    if m == "blad":
        sys.exit("Debian")
    if m:
        s = open("jadro/wersja.env").read()
        open("jadro/wersja.env", "w").write(s.replace("3.20260925.1~deb13u1", m))
    sys.exit(0)
open("strefy/przegladarka.txt", "w").write("firefox-esr 140.2\n")
open("strefy/discord.txt", "w").write("libnss3 3.111\n")
if os.environ.get("ROBOT_TEST_BAZA") == "1":
    open("strefy/baza.txt", "a").write("pkg2 1.0\n")
EOF
printf '{"releases":[{"version":"7.3.5","moniker":"stable","iseol":false}]}\n' > "$T/releases.json"
r() { git -C "$T/rob" "$@"; }
r remote add origin "$T/rob-zdalne.git"
r add -A && r commit -q -m "0.22.0" && r tag k1-v0.22.0
r checkout -q -b beta && echo "0.22.2" > "$T/rob/VERSION" && r commit -qam "beta 0.22.2" && r tag k1-v0.22.2
r push -q origin main beta --tags
r checkout -q main

OUT=$(ROBOT_RELEASES_URL="file://$T/releases.json" bash "$T/rob/scripts/robot.sh")
rowne "$(cat "$T/rob/VERSION")" 0.22.3 "robot.sh: bierze 0.22.3 ze wspólnego licznika (tag k1-v0.22.2 na beta)"
printf '%s\n' "$OUT" | grep -qx 'wersja=0.22.3' && ok || zle "robot.sh: wyjście wersja=0.22.3"
grep -q '^## \[0.22.3\] — ' "$T/rob/CHANGELOG.md" && ok || zle "robot.sh: wpis 0.22.3 w CHANGELOG"
# 0.25.0 (ADR 0094): the same compatibility of the base — the application's table and version stay (its own robot)
rowne "$(cat "$T/rob/strefy/discord.txt")" "libnss3 3.110" "robot.sh: tabela aplikacji bez nowej zgodności bez zmian"
rowne "$(cut -d' ' -f2 "$T/rob/strefy/sklep.txt")" 1.0.0 "robot.sh: wersja aplikacji bez nowej zgodności bez zmian"
# 0.31.0 (ADR 0119): a newer microcode of Intel in the entry; an error of its source holds nothing
r checkout -q -- VERSION CHANGELOG.md strefy/przegladarka.txt
OUT=$(ROBOT_TEST_MIKROKOD=3.20270210.1 ROBOT_RELEASES_URL="file://$T/releases.json" bash "$T/rob/scripts/robot.sh")
grep -q '^- \*\*Intel processor microcode\*\* (2027-02-10)' "$T/rob/CHANGELOG.md" &&
    grep -q '^- \*\*Mikrokod procesorów Intela\*\* (2027-02-10)' "$T/rob/CHANGELOG.md" && ok || zle "robot.sh: mikrokod w obu językach wpisu"
printf '%s\n' "$OUT" | grep -q '^galaz=robot/mikrokod-przegladarka-' && ok || zle "robot.sh: gałąź z mikrokodem"
r checkout -q -- VERSION CHANGELOG.md strefy/przegladarka.txt jadro/wersja.env
OUT=$(ROBOT_TEST_MIKROKOD=blad ROBOT_RELEASES_URL="file://$T/releases.json" bash "$T/rob/scripts/robot.sh" 2>/dev/null)
printf '%s\n' "$OUT" | grep -qx 'co=zmiana' && printf '%s\n' "$OUT" | grep -q '^::warning title=Intel microcode' && ok ||
    zle "robot.sh: błąd źródła mikrokodu nie zatrzymuje reszty"
# a new compatibility: the table follows the base and the application gets a new version
r checkout -q -- VERSION CHANGELOG.md strefy/przegladarka.txt
OUT=$(ROBOT_TEST_BAZA=1 ROBOT_RELEASES_URL="file://$T/releases.json" bash "$T/rob/scripts/robot.sh")
rowne "$(cat "$T/rob/strefy/discord.txt")" "libnss3 3.111" "robot.sh: nowa zgodność — nowa tabela aplikacji"
rowne "$(cut -d' ' -f2 "$T/rob/strefy/sklep.txt")" 1.0.1 "robot.sh: nowa zgodność — nowa wersja aplikacji"
(cd "$T/rob" && python3 -I scripts/wersje-aplikacji.py --sprawdz) >/dev/null && ok || zle "robot.sh: strefy/sklep.txt po nowej zgodności"
printf '%s\n' "$OUT" | grep -q '^galaz=robot/przegladarka-discord-' && ok || zle "robot.sh: gałąź z nazwą aplikacji"
r checkout -q -- VERSION CHANGELOG.md strefy/

# Beta już w 0.23.0 — robot zostaje w MINOR Głównej (0.22.4)
r checkout -q beta && echo "0.23.0" > "$T/rob/VERSION" && r commit -qam "beta 0.23.0" && r tag k1-v0.23.0 && r push -q origin beta --tags
r checkout -q main && r tag k1-v0.22.3 && r push -q origin k1-v0.22.3
ROBOT_RELEASES_URL="file://$T/releases.json" bash "$T/rob/scripts/robot.sh" >/dev/null
rowne "$(cat "$T/rob/VERSION")" 0.22.4 "robot.sh: przy Becie 0.23.0 zostaje w MINOR Głównej (0.22.4)"

# PATCH 255 — błąd (nowy MINOR)
r checkout -q -- VERSION CHANGELOG.md strefy/
r tag k1-v0.22.255 && r push -q origin k1-v0.22.255
ROBOT_RELEASES_URL="file://$T/releases.json" bash "$T/rob/scripts/robot.sh" >/dev/null 2>&1 \
    && zle "robot.sh: PATCH 255 miał być błędem" || ok

# --- 5. robot.yml: straże ---
if python3 -I - "$REPO/.github/workflows/robot.yml" <<'EOF'; then ok; else zle "robot.yml: straże"; fi
import sys, yaml
y = yaml.safe_load(open(sys.argv[1], encoding="utf-8"))
kroki = y["jobs"]["robot"]["steps"]
zle = []
if not any("jadro/wersja.env|strefy/[a-z0-9-]+\\.txt|VERSION|CHANGELOG.md" in s.get("run", "") for s in kroki):
    zle.append("zmieniona lista dozwolonych plików T8")
if not any("--exclude-pre-releases" in s.get("run", "") for s in kroki):
    zle.append("liczenie 7 dni nie wyklucza wydań wstępnych Beta")
nb = [s for s in kroki if "na-bete" in s.get("run", "")]
if len(nb) != 1:
    zle.append("brak pojedynczego kroku wydanie na-bete")
else:
    run, war = nb[0].get("run", ""), str(nb[0].get("if", ""))
    if "PROBA == '0'" not in war or "wydane == '1'" not in war:
        zle.append("na-bete nie jest pilnowane warunkiem wydane==1 i PROBA==0")
    if "beta-rowna-glownej.sh" not in run:
        zle.append("na-bete nie sprawdza beta-rowna-glownej.sh")
for z in zle:
    print("  robot.yml:", z)
sys.exit(1 if zle else 0)
EOF

rm -rf "$T"
echo "test_synchronizacja: sprawdzeń $N, błędów $BLEDY"
[ "$BLEDY" -eq 0 ]
