#!/bin/sh
# Nowa aplikacja ze Sklepu według przepisu z AGENTS.md (0.26.0, ADR 0097) na hoście: w kopii drzewa powstaje aplikacja
# „edytor” z pakietów Debiana (program w warstwie). Najpierw sam wiersz K1_STREFY — scripts/sprawdz-aplikacje.py wymienia
# wszystko, czego brakuje; potem krok po kroku to, co mówi, aż do kompletu. Tabele przyjmuje też kompilator: numery profilu
# i UID liczone za nowym wierszem. NEGATYWNE: profil i UID wzięte z cudzego wiersza, paczka bez wiersza K1_APL_PACZKI.
# Użycie: sh testy/host/test_aplikacje_sklepu.sh NAGLOWKI_JADRA KATALOG_ROBOCZY (Makefile: host-test_aplikacje_sklepu).
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
NAGLOWKI=$(cd "${1:?NAGLOWKI_JADRA}" && pwd)
T=${2:?KATALOG_ROBOCZY}
rm -rf "$T" && mkdir -p "$T" && T=$(cd "$T" && pwd)
BLEDY=0 N=0
ok() { N=$((N + 1)); }
zle() { N=$((N + 1)); BLEDY=$((BLEDY + 1)); echo "test_aplikacje_sklepu: BŁĄD: $*"; }

D=$T/drzewo
mkdir -p "$D/docs"
cp -r "$REPO/src" "$REPO/scripts" "$REPO/strefy" "$D/"
cp -r "$REPO/docs/komponenty" "$REPO/docs/WYGLAD.md" "$D/docs/"
sprawdz() { python3 -I "$D/scripts/sprawdz-aplikacje.py" "$D"; }
brakuje() { # $1 — words of the message, $2 — what is checked
    if sprawdz | grep -q "aplikacja edytor: brak $1"; then ok; else zle "$2"; fi
}
komplet() { if w=$(sprawdz); then ok; else zle "$1: $w"; fi; }
kompiluje() {
    gcc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -fsyntax-only -isystem "$NAGLOWKI" -I"$D/src/wspolne" -I"$D/src/grafika" \
        -I"$D/src/strefa/gosc" "$D/src/wspolne/k1_uslugi.c" "$D/src/strefa/gosc/aplikacja.c" 2>/dev/null
}
komplet "aplikacje tego repozytorium"
if kompiluje; then ok; else zle "tabele tego repozytorium się nie kompilują"; fi

# The Sklep's workflow builds only `make programy-strefy`: everything zbuduj-strefe.sh asks make for is in that list
SPIS=" $(make -s -C "$REPO" spis-programow-strefy) "
Z=$REPO/scripts/zbuduj-strefe.sh
CHCE="$(sed -n 's/^for p in \(.*\); do \[ -x "$K1_BUDOWA\/bin\/$p" \].*/\1/p' "$Z" | tr ' ' '\n' | sed 's/^/bin\//')
$(sed -n 's/^[A-Z]*=$K1_BUDOWA\/\(.*\.so\)$/\1/p' "$Z")"
[ "$(echo "$CHCE" | wc -l)" -ge 6 ] || zle "nie widać, czego chce zbuduj-strefe.sh: $CHCE"
for p in $CHCE; do
    case $SPIS in *" $p "*) ok ;; *) zle "programy-strefy (Makefile) bez $p — Sklep się nie zbuduje" ;; esac
done

# strefa $1 $2 $3 — the row of the new application: its profile, its UID, the MB of a maker's package
cp "$D/src/wspolne/k1_uslugi.h" "$T/k1_uslugi.h"
strefa() {
    python3 -I - "$T/k1_uslugi.h" "$D/src/wspolne/k1_uslugi.h" "$1" "$2" "$3" <<'PY'
import re, sys
t = open(sys.argv[1], encoding="utf-8").read()
od = t.index("#define K1_STREFY(X)")
do = t.index("\n\n", od)
nr = 1 + max(int(n) for n in re.findall(r"X\(\w+, *(\d+),", t[od:do]))
wiersz = (f' \\\n    X(EDYTOR, {nr}, {sys.argv[3]}, {sys.argv[4]}, "edytor", "Edytor", "", 256, 2, 0x4A6FA5, STALA, EDYTOR, 0, '
          f'"Teksty", 1, 0, "z Edytora", "baza", 0, SKLEP, "Edytor tekstu.", {sys.argv[5]}, 0)')
open(sys.argv[2], "w", encoding="utf-8").write(t[:do] + wiersz + t[do:])
PY
}
PROFIL=$(python3 -I - "$REPO/src/wspolne/k1_uslugi.h" <<'PY'
import re, sys
t = open(sys.argv[1], encoding="utf-8").read()
def blok(m):
    od = t.index(f"#define {m}(X)")
    return t[od:t.index("\n\n", od)]
s, a, z = blok("K1_SYSTEM"), blok("K1_APLIKACJE"), blok("K1_STREFY")
uid = 1 + max(int(u) for u in re.findall(r"X\(\w+, *\d+, *\d+, *(\d+)", z))
ile = len(re.findall(r"\bX\([A-Z]", s)) + len(re.findall(r"\bX\([A-Z]", a)) + len(re.findall(r"\bX\([A-Z]", z))
print(ile - 1, uid)  # K1_PROFIL_NASTEPNY: FILMY and POSREDNIK are the two rows without a number of their own
PY
)
UID_=${PROFIL#* } PROFIL=${PROFIL% *}
strefa "$PROFIL" "$UID_" 0
brakuje "wiersza K1_APL_STREFY" "aplikacja bez programu niezauważona"
brakuje "ikony K1_IK_EDYTOR" "aplikacja bez ikony niezauważona"
brakuje "korzeni pakietów" "aplikacja bez pakietów niezauważona"
brakuje "tabeli strefy/edytor.txt" "aplikacja bez tabeli pakietów niezauważona"
brakuje "wersji w strefy/sklep.txt" "aplikacja bez wersji niezauważona"
brakuje "testu scripts/test-edytor.sh" "aplikacja bez testu niezauważona"
brakuje "opisu w docs/komponenty/sklep.md" "aplikacja bez opisu niezauważona"

# the recipe, in its order: the program, the icon, the packages, the version, the test, the documents
sed -i 's|^#define K1_APL_STREFY(X).*|&\n    X("edytor", WARSTWA, "/usr/bin/edytor", ZWYKLY, "", "", "", 5000, 0) \\|' "$D/src/strefa/gosc/aplikacja.h"
sed -i 's|K1_IK_DISCORD,|& K1_IK_EDYTOR,|' "$D/src/wspolne/k1_ikony.h"
sed -i 's|\[K1_IK_DISCORD\] = IK(ik_discord),|& [K1_IK_EDYTOR] = IK(ik_discord),|' "$D/src/przybornik/k1_ikony.c"
sed -i 's|^APLIKACJE = \[|&("edytor", ["edytor"], "warstwy Edytora"), |' "$D/scripts/odswiez-strefe.py"
printf 'edytor 1.0-1 debian x pool/e/edytor.deb\n' > "$D/strefy/edytor.txt"
python3 -I "$D/scripts/wersje-aplikacji.py" --nowa edytor > /dev/null
touch "$D/scripts/test-edytor.sh"
echo 'Edytor — edytor tekstu.' >> "$D/docs/komponenty/sklep.md"
echo 'Edytor — niebieskie koło.' >> "$D/docs/WYGLAD.md"
komplet "aplikacja według przepisu"
if python3 -I "$D/scripts/wersje-aplikacji.py" --sprawdz && python3 -I "$D/scripts/wersje-aplikacji.py" | grep -q "^[0-9]* edytor 1.0.0 0$"
then ok; else zle "pierwsza wersja aplikacji w strefy/sklep.txt"; fi
if kompiluje; then ok; else zle "tabele z nową aplikacją się nie kompilują"; fi

# 0.28.0 (ADR 0103): the application with its own English version — a second table, one version for both
sed -i 's|^APLIKACJE_EN = {|&"edytor": ["edytor-en"]|' "$D/scripts/odswiez-strefe.py"
brakuje "zgodności wersji angielskiej" "wersja angielska bez tabeli niezauważona"
printf 'edytor-en 1.0-1 debian x pool/e/edytor-en.deb\n' > "$D/strefy/edytor-en.txt"
if python3 -I "$D/scripts/wersje-aplikacji.py" --sprawdz > /dev/null; then zle "nowa tabela angielska bez nowej wersji"; else ok; fi
python3 -I "$D/scripts/wersje-aplikacji.py" --nowa edytor-en > /dev/null
komplet "aplikacja z osobną wersją angielską"
if python3 -I "$D/scripts/wersje-aplikacji.py" --sprawdz; then ok; else zle "wersja po tabeli angielskiej"; fi
if [ "$(python3 -I "$D/scripts/aplikacje-sklepu.py" --warstwy | tr '\n' ' ')" = "discord libreoffice spotify edytor edytor-en " ]
then ok; else zle "warstwy do zbudowania"; fi

# NEGATYWNE: somebody else's numbers do not build; a package without its row
strefa $((PROFIL - 1)) "$UID_" 0; if kompiluje; then zle "profil innego wiersza przyjęty"; else ok; fi
strefa $((PROFIL + 1)) "$UID_" 0; if kompiluje; then zle "pominięty numer profilu przyjęty"; else ok; fi
strefa "$PROFIL" 401 0; if kompiluje; then zle "UID dekodera filmów przyjęty"; else ok; fi
strefa "$PROFIL" "$UID_" 40
brakuje "zgodności: program z warstwy" "program z warstwy z paczką producenta niezauważony"
sed -i 's|X("edytor", WARSTWA|X("edytor", PACZKA|' "$D/src/strefa/gosc/aplikacja.h"
brakuje "wiersza K1_APL_PACZKI" "paczka bez wiersza niezauważona"

echo "test_aplikacje_sklepu: $N sprawdzeń, $BLEDY błędów"
[ "$BLEDY" = 0 ]
