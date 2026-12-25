#!/bin/sh
# Skrypty wydań obu gałęzi (0.22.0 krok 6, ADR 0090) na hoście, bez GitHuba:
#   1. scripts/nastepna-wersja.sh — wspólny licznik: tagi + VERSION gałęzi main i beta w kopii repozytorium z udawanym
#      zdalnym (git init --bare); bez beta, z beta, MINOR bez niczego, PATCH 255, zły MINOR
#   2. scripts/opisy-wersji.py — wpisy „BETA”: ogłoszenie Głównej ich nie opisuje, ogłoszenie Bety tak; --sprawdz je przyjmuje
#   3. scripts/notatki-wydania.py — tytuł i treść z wpisu „BETA”, brak wpisu = błąd; od 0.30.0 najpierw po angielsku, niżej
#      po polsku, a --sprawdz nie przyjmuje wpisu, który nie zaczyna się od angielskiego opisu
#   4. scripts/pliki-wydania.sh — Beta bez ogłoszenia formatu 1, k1-galaz-beta tylko ogłoszenie; od 0.25.0 bez katalogu
#      i obrazów Sklepu (poza katalogiem formatu 1 przeniesionym do wydania Głównego)
#   5. .github/workflows/k1.yml — tylko budowa beta pisze do k1-galaz-beta; wydanie Bety nigdy „latest”; straż „latest”
#   6. .github/workflows/*.yml — to, co widać na liście przebiegów w Actions, jest po angielsku
# Użycie: sh testy/host/test_wydania.sh KATALOG_ROBOCZY (Makefile: host-test_wydania).
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
T=${1:?KATALOG_ROBOCZY}
rm -rf "$T" && mkdir -p "$T" && T=$(cd "$T" && pwd)
BLEDY=0 N=0
ok() { N=$((N + 1)); }
zle() { N=$((N + 1)); BLEDY=$((BLEDY + 1)); echo "test_wydania: BŁĄD: $*"; }
rowne() { if [ "$1" = "$2" ]; then ok; else zle "$3: jest „$1”, miało być „$2”"; fi; }

# --- 1. nastepna-wersja.sh ---
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
export GIT_AUTHOR_NAME=k1 GIT_AUTHOR_EMAIL=k1@test GIT_COMMITTER_NAME=k1 GIT_COMMITTER_EMAIL=k1@test
git init -q --bare "$T/zdalne.git"
git init -q -b main "$T/praca"
mkdir -p "$T/praca/scripts"
cp "$REPO/scripts/nastepna-wersja.sh" "$T/praca/scripts/"
g() { git -C "$T/praca" "$@"; }
wersja() { echo "$1" > "$T/praca/VERSION"; g add VERSION; g commit -q -m "v$1"; }
g remote add origin "$T/zdalne.git"
wersja 0.21.5; g tag k1-v0.21.5
wersja 0.22.0; g tag k1-v0.22.0
wersja 0.22.1; g tag k1-v0.22.1
wersja 0.22.2
g push -q origin main --tags
nw() { sh "$T/praca/scripts/nastepna-wersja.sh" "$@" 2>/dev/null; }
rowne "$(nw)" 0.22.3 "bez gałęzi beta: VERSION main 0.22.2 > tagi"
rowne "$(nw 0.21)" 0.21.6 "MINOR 0.21: tylko tag 0.21.5"
g checkout -q -b beta; wersja 0.22.3; g push -q origin beta; g checkout -q main
rowne "$(nw)" 0.22.4 "VERSION beta 0.22.3 (jeszcze bez tagu)"
g tag k1-v0.22.6 beta; g push -q origin k1-v0.22.6
rowne "$(nw 0.22)" 0.22.7 "tag 0.22.6 ponad VERSION obu gałęzi"
g checkout -q beta; wersja 0.23.0; g push -q origin beta; g checkout -q main
rowne "$(nw 0.23)" 0.23.1 "Beta już w 0.23"
rowne "$(nw)" 0.22.7 "robot zostaje w MINOR Głównej (VERSION tego drzewa)"
rowne "$(nw 0.24)" 0.24.0 "MINOR bez tagów i VERSION"
wersja 0.22.255; g push -q origin main
if nw >/dev/null; then zle "PATCH 255 — miał być błąd (nowy MINOR)"; else ok; fi
for zly in 0 0.22.1 a.b 0.22x ""; do
    if [ -n "$zly" ] && nw "$zly" >/dev/null; then zle "zły MINOR „$zly” przyjęty"; else ok; fi
done
K1_ZDALNE=brak nw >/dev/null && zle "brak zdalnego repozytorium — miał być błąd" || ok

# --- 2. opisy-wersji.py ---
C=$T/CHANGELOG.md
cat > "$C" <<'EOF'
# Historia zmian

## [0.22.4] — 2026-12-20

Opis w K1: Przeniesienie z Bety: nowy wygląd Ustawień.

## [0.22.3] BETA — 2026-12-18

Opis w K1: Nowy wygląd Ustawień (Beta).

Szczegóły Bety.

## [0.22.2] — 2026-12-17

<!-- k1: poprawki -->

## [0.22.1] BETA — 2026-12-16

Opis w K1: Pierwsza Beta.

## [0.22.0] — 2026-12-15

Opis w K1: Gałąź Beta.
EOF
OP="python3 -I $REPO/scripts/opisy-wersji.py"
rowne "$($OP "$C" 0.22.4 | cut -f1 | tr '\n' ' ')" "0.22.4 0.22.2 0.22.0 " "Główna: bez wpisów BETA"
rowne "$($OP --galaz glowna "$C" 0.22.4 | cut -f1 | tr '\n' ' ')" "0.22.4 0.22.2 0.22.0 " "--galaz glowna = domyślnie"
rowne "$($OP --galaz beta "$C" 0.22.3 | cut -f1 | tr '\n' ' ')" "0.22.3 0.22.2 0.22.1 0.22.0 " "Beta: wszystkie wpisy"
rowne "$($OP --galaz beta "$C" 0.22.3 | head -n 1)" "$(printf '0.22.3\topis\tNowy wygląd Ustawień (Beta).')" "opis wpisu BETA"
if $OP --sprawdz "$C" >/dev/null; then ok; else zle "--sprawdz nie przyjął wpisów BETA"; fi
$OP --galaz zla "$C" 0.22.3 >/dev/null 2>&1 && zle "--galaz zla przyjęte" || ok
printf '## [0.22.5] BETA — 2026-12-21\n\nBez opisu.\n\n' | cat - "$C" > "$C.2"
$OP --sprawdz "$C.2" >/dev/null && zle "wpis BETA bez „Opis w K1:” przeszedł --sprawdz" || ok
# 0.23.0: a character K1 cannot show stopped the release build of Beta — --sprawdz catches it before the merge
printf '## [0.22.5] BETA — 2026-12-21\n\nOpis w K1: Ustawienia → Ekran.\n\n' | cat - "$C" > "$C.3"
$OP --sprawdz "$C.3" | grep -q "znaki spoza tabeli K1: →" && ok || zle "--sprawdz przyjął „→” w opisie"
printf '## [0.22.5] BETA — 2026-12-21\n\nOpis w K1: Ustawienia (Ekran) — „nowe” … 100 %%.\n\n' | cat - "$C" > "$C.4"
$OP --sprawdz "$C.4" >/dev/null && ok || zle "--sprawdz odrzucił znaki z tabeli K1"

# --- 3. notatki-wydania.py ---
NW="python3 -I $REPO/scripts/notatki-wydania.py"
rowne "$($NW --tytul 0.22.3 beta)" "Kons K1 0.22.3 BETA" "tytuł Bety"
rowne "$($NW --tytul 0.22.4 glowna)" "Kons K1 0.22.4" "tytuł Głównej"
B=$($NW "$C" 0.22.3 beta "podpisane" https://example.invalid/k1)
case $B in "## Kons K1 0.22.3 BETA"*"Wydanie wstępne gałęzi **Beta**"*"Szczegóły Bety."*"k1-0.22.3-usb.img.xz"*) ok ;;
*) zle "notatki Bety: brak tytułu, zdania o Becie, treści wpisu albo plików" ;; esac
case $B in *"Opis w K1"*) zle "notatki z wierszem „Opis w K1:”" ;; *) ok ;; esac
case $($NW "$C" 0.22.4 glowna "podpisane" https://example.invalid/k1) in *"gałęzi **Beta**"*) zle "notatki Głównej mówią o Becie" ;; *) ok ;; esac
$NW "$C" 0.22.9 glowna x y >/dev/null 2>&1 && zle "notatki bez wpisu wersji" || ok
# since 0.30.0: English at the top, Polish under it
wpis_30() { printf '## [0.30.0] BETA — 2026-12-26\n\n%b\n\n' "$1" | cat - "$C" > "$C.5"; }
wpis_30 '**Touchpads.** Pinch to zoom.\n\n### Added\n- English line.\n\n### Po polsku\n\n**Gładziki.**\n\nOpis w K1: Gładziki.\n\n### Dodane\n- Polski wiersz.'
$OP --sprawdz "$C.5" >/dev/null && ok || zle "--sprawdz odrzucił wpis angielski i polski"
rowne "$($OP --galaz beta "$C.5" 0.30.0 | head -n 1)" "$(printf '0.30.0\topis\tGładziki.')" "opis w K1 z części polskiej"
B=$($NW "$C.5" 0.30.0 beta "podpisane kluczem K1" https://example.invalid/k1)
case $B in "## Kons K1 0.30.0 BETA"*"Pre-release"*"Pinch to zoom."*"English line."*"### Release files"*"k1-0.30.0-usb.img.xz"*"signed with the K1 key"*"## Po polsku"*"Wydanie wstępne"*"**Gładziki.**"*"Polski wiersz."*"### Pliki wydania"*"podpisane kluczem K1"*) ok ;;
*) zle "notatki 0.30.0: nie po kolei angielski, potem polski" ;; esac
case $B in *"Opis w K1"*|*"### Po polsku"*) zle "notatki 0.30.0: wiersz „Opis w K1:” albo granica wpisu" ;; *) ok ;; esac
for zly in 'Opis w K1: Bez angielskiego.' '### Po polsku\n\nOpis w K1: Pusto nad granicą.' 'Tylko zażółcony tekst.\n\n### Po polsku\n\nOpis w K1: Polski nad granicą.' \
           'English.\n\n### Po polsku\n\nOpis w K1: Raz.\n\n### Po polsku\n\nDwa.'; do
    wpis_30 "$zly"
    $OP --sprawdz "$C.5" >/dev/null && zle "--sprawdz przyjął wpis 0.30.0: $zly" || ok
done

# --- 4. pliki-wydania.sh ---
PW="sh $REPO/scripts/pliki-wydania.sh"
G=$($PW glowna 0.22.4 W) BT=$($PW beta 0.22.3 W)
printf '%s\n' "$G" | grep -qx W/k1-ogloszenie.bin && ok || zle "Główna bez k1-ogloszenie.bin (format 1)"
printf '%s\n' "$BT" | grep -qx W/k1-ogloszenie.bin && zle "Beta z k1-ogloszenie.bin (format 1)" || ok
for f in k1-0.22.3.iso k1-0.22.3-usb.img.xz k1-0.22.3.k1a k1-ogloszenie2.bin SHA256SUMS; do
    printf '%s\n' "$BT" | grep -qx "W/$f" && ok || zle "Beta bez $f"
done
# 0.25.0 (ADR 0094): no catalog of the Sklep or application images in a K1 release (they live in k1-sklep); only Main
# carries the frozen format-1 catalog for K1 up to 0.24.x, when k1.yml put it into the directory
printf '%s\n' "$G" "$BT" | grep -q 'k1-sklep' && zle "wydanie K1 z katalogiem albo obrazem Sklepu" || ok
mkdir -p "$T/w" && : > "$T/w/k1-sklep.bin"
$PW glowna 0.22.4 "$T/w" | grep -qx "$T/w/k1-sklep.bin" && ok || zle "Główna bez przeniesionego katalogu formatu 1"
$PW beta 0.22.3 "$T/w" | grep -q 'k1-sklep' && zle "Beta z katalogiem formatu 1" || ok
rowne "$($PW --galaz-beta W | tr '\n' ' ')" "W/k1-ogloszenie2.bin " "k1-galaz-beta: samo ogłoszenie"
$PW beta 0.22 W >/dev/null 2>&1 && zle "zła wersja przyjęta" || ok
$PW obie 0.22.3 W >/dev/null 2>&1 && zle "zła gałąź przyjęta" || ok

# --- 5. k1.yml: straże ---
if python3 -I - "$REPO/.github/workflows/k1.yml" <<'EOF'; then ok; else zle "k1.yml: straże gałęzi"; fi
import sys, yaml
k = yaml.safe_load(open(sys.argv[1], encoding="utf-8"))
kroki = k["jobs"]["k1"]["steps"]
zle = []
for s in kroki:
    run, war = s.get("run", ""), str(s.get("if", ""))
    if "k1-galaz-beta" in run and ("upload" in run or "create" in run) and "Guard" not in s["name"]:
        if "refs/heads/beta" not in war or "refs/heads/main" in war:
            zle.append(f"{s['name']}: pisze do k1-galaz-beta nie tylko z beta")
    if "gh release create \"$TAG\"" in run and '--prerelease --latest=false' not in run:
        zle.append(f"{s['name']}: wydanie Bety może być „latest”")
if not any("Guard" in s["name"] and "releases/latest" in s.get("run", "") for s in kroki):
    zle.append("brak straży „latest”")
if "beta" not in k[True]["push"]["branches"]:
    zle.append("push z beta nie buduje")
if "refs/heads/beta" not in k["jobs"]["k1"]["env"]["K1_GALAZ"]:
    zle.append("K1_GALAZ nie z gałęzi")
for z in zle:
    print("  k1.yml:", z)
sys.exit(1 if zle else 0)
EOF

# --- 6. what the list of runs in Actions shows is in English (the owner, 2026-12-25): no Polish letters in the names of the
# workflows, runs, steps and inputs, and none in what a run writes to its summary or as an error, warning or notice ---
if python3 -I - "$REPO"/.github/workflows/*.yml <<'EOF'; then ok; else zle "opisy w Actions nie po angielsku"; fi
import re, sys, yaml
PL = re.compile("[ąćęłńóśźżĄĆĘŁŃÓŚŹŻ]")
zle = []
for p in sys.argv[1:]:
    y = yaml.safe_load(open(p, encoding="utf-8"))
    napisy = [y["name"], y.get("run-name", "")]
    napisy += [str(w.get("description", "")) for w in ((y[True].get("workflow_dispatch") or {}).get("inputs") or {}).values()]
    for j in y["jobs"].values():
        for s in j["steps"]:
            napisy.append(s.get("name", ""))
            napisy += [w for w in s.get("run", "").splitlines() if re.search(r"::(error|warning|notice|group)::|gh issue create", w)
                       or ("GITHUB_STEP_SUMMARY" in w and "grep" not in w)]
    zle += [f"{p.rsplit('/', 1)[-1]}: {n.strip()[:120]}" for n in napisy if PL.search(n)]
for z in zle:
    print("  Actions:", z)
sys.exit(1 if zle else 0)
EOF

rm -rf "$T"
echo "test_wydania: sprawdzeń $N, błędów $BLEDY"
[ "$BLEDY" -eq 0 ]
