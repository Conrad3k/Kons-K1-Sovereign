#!/bin/sh
# Łatki jądra K1 (0.31.0, ADR 0119): scripts/latki-jadra.sh na małym drzewie źródeł — nałożenie, łatka, która jest już w Linuksie,
# łatka, która nie pasuje (budowa idzie dalej, ostrzeżenie dla robota), i zdjęcie, gdy jądro z łatkami się nie buduje.
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
blad() { echo "test_latki_jadra: BŁĄD: $*" >&2; exit 1; }
SKRYPT=$REPO/scripts/latki-jadra.sh
export K1_LATKI=$T/latki GITHUB_ACTIONS=true
mkdir -p "$K1_LATKI"
drzewo() { rm -rf "$T/zr"; mkdir -p "$T/zr"; seq 1 40 > "$T/zr/a.c"; seq 101 140 > "$T/zr/b.c"; }
latka() { # $1 = number and name, $2 = file, $3 = sed command that makes the change
    mkdir -p "$T/x/a" "$T/x/b"; cp "$T/zr/$2" "$T/x/a/$2"; sed "$3" "$T/zr/$2" > "$T/x/b/$2"
    (cd "$T/x" && diff -u "a/$2" "b/$2" > "$K1_LATKI/$1.patch") || true
    rm -rf "$T/x"
}
stan() { grep -q "^$1$(printf '\t')$2$(printf '\t')" "$T/zr/.k1-latki" || blad "$3: $(cat "$T/zr/.k1-latki")"; }

drzewo; latka 0001-pierwsza a.c '20a\nowe'; latka 0002-druga b.c 's/^120$/zmiana/'
wynik=$("$SKRYPT" naloz "$T/zr")
stan 0001 jest "łatka nałożona"; stan 0002 jest "druga łatka nałożona"
[ "$(sed -n 21p "$T/zr/a.c")" = nowe ] && grep -qx zmiana "$T/zr/b.c" || blad "źródła bez zmian z łatek"
case $wynik in *::warning*) blad "ostrzeżenie bez powodu" ;; esac

# a newer Linux: the code moved a little (the patch still fits)
drzewo; sed -i '1i\wyzej\nwyzej2' "$T/zr/a.c"
"$SKRYPT" naloz "$T/zr" >/dev/null; stan 0001 jest "łatka po przesunięciu kodu"

# Linux has the change of 0001 already; the place of 0002 is gone
drzewo; sed -i '20a\nowe' "$T/zr/a.c"; echo inne > "$T/zr/b.c"
wynik=$("$SKRYPT" naloz "$T/zr") || blad "łatka, która nie pasuje, zatrzymała budowę"
stan 0001 w-linuksie "zmiana jest już w Linuksie"; stan 0002 pominieta "łatka nie pasuje"
[ "$(grep -cx nowe "$T/zr/a.c")" = 1 ] || blad "zmiana nałożona drugi raz"
[ "$(cat "$T/zr/b.c")" = inne ] || blad "łatka, która nie pasuje, zmieniła źródła"
[ "$(echo "$wynik" | grep -c '^::warning title=K1 kernel patches::')" = 2 ] || blad "brak ostrzeżeń dla robota: $wynik"

# the kernel does not build with the patches: the sources as they were
drzewo; cp "$T/zr/a.c" "$T/a"; cp "$T/zr/b.c" "$T/b"
"$SKRYPT" naloz "$T/zr" >/dev/null
wynik=$("$SKRYPT" zdejmij "$T/zr")
cmp -s "$T/zr/a.c" "$T/a" && cmp -s "$T/zr/b.c" "$T/b" || blad "zdjęcie łatek nie przywraca źródeł"
stan 0001 pominieta "zdjęta"; stan 0002 pominieta "zdjęta"
echo "$wynik" | grep -q '^::warning title=K1 kernel patches::0001-pierwsza' || blad "brak ostrzeżenia po zdjęciu"

# the real patches of the repository are well-formed and in the table of jadro/latki/README.md
for p in "$REPO"/jadro/latki/*.patch; do
    grep -q "^| \`$(basename "$p")\` |" "$REPO/jadro/latki/README.md" || blad "$(basename "$p") bez wiersza w jadro/latki/README.md"
done
echo "test_latki_jadra: OK"
