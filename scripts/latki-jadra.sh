#!/bin/sh
# Łatki jądra K1 (0.31.0, ADR 0119): nakłada jadro/latki/*.patch na rozpakowane źródła. Woła go scripts/zbuduj-jadro.sh.
#
#   scripts/latki-jadra.sh naloz KATALOG_ŹRÓDEŁ   — każda łatka osobno; ta, która nie pasuje, zostaje pominięta
#   scripts/latki-jadra.sh zdejmij KATALOG_ŹRÓDEŁ  — zdejmuje nałożone (jądro z nimi się nie zbudowało)
#
# Łatka nigdy nie zatrzymuje budowy (jadro/latki/README.md): robot ma wydać nowe jądro także wtedy, gdy łatka do niego nie
# pasuje. Stan każdej: KATALOG_ŹRÓDEŁ/.k1-latki, „NUMER<tab>stan<tab>plik”, stan: jest | w-linuksie | pominieta.
# W GitHub Actions pominięta łatka to ostrzeżenie „K1 kernel patches” — robot.yml robi z niego Issue.
# Test: testy/host/test_latki_jadra.sh. Inny katalog łatek (test): K1_LATKI.
. "$(dirname "$0")/wspolne.sh"

LATKI=${K1_LATKI:-$K1_REPO/jadro/latki}
[ $# -eq 2 ] && [ -d "$2" ] || blad "użycie: scripts/latki-jadra.sh naloz|zdejmij KATALOG_ŹRÓDEŁ"
STAN=$2/.k1-latki

ostrzez() { # $1 = English, for the robot's Issue
    [ -z "${GITHUB_ACTIONS:-}" ] || printf '::warning title=K1 kernel patches::%s\n' "$1"
}
pasuje() { patch -d "$ZR" -p1 -f -s --dry-run "$@" >/dev/null 2>&1; }
ZR=$2

case $1 in
naloz)
    : > "$STAN.nowy"
    for p in "$LATKI"/*.patch; do
        [ -f "$p" ] || continue
        n=$(basename "$p"); nr=${n%%-*}
        if pasuje -R -i "$p"; then # first: patch(1) would put the same lines in a second time
            s=w-linuksie; info "łatka jądra $n: jest już w Linuksie $K1_JADRO_WERSJA"
            ostrzez "$n: Linux $K1_JADRO_WERSJA already has this change, the patch can be removed"
        elif pasuje -i "$p"; then
            patch -d "$ZR" -p1 -f -s --no-backup-if-mismatch -i "$p" >/dev/null
            s=jest; info "łatka jądra $n: nałożona"
        else
            s=pominieta; info "UWAGA: łatka jądra $n nie pasuje do Linuksa $K1_JADRO_WERSJA — budowa bez niej"
            ostrzez "$n: does not apply to Linux $K1_JADRO_WERSJA, the kernel was built without it"
        fi
        printf '%s\t%s\t%s\n' "$nr" "$s" "$n" >> "$STAN.nowy"
    done
    mv "$STAN.nowy" "$STAN"
    ;;
zdejmij)
    [ -f "$STAN" ] || exit 0
    : > "$STAN.nowy"
    LC_ALL=C sort -r "$STAN" | while IFS="$(printf '\t')" read -r nr s n; do
        if [ "$s" = jest ]; then
            patch -d "$ZR" -p1 -f -s --no-backup-if-mismatch -R -i "$LATKI/$n" >/dev/null
            s=pominieta; info "UWAGA: łatka jądra $n zdjęta — jądro z łatkami się nie buduje"
            ostrzez "$n: Linux $K1_JADRO_WERSJA does not build with the patches of K1, the kernel was built without it"
        fi
        printf '%s\t%s\t%s\n' "$nr" "$s" "$n" >> "$STAN.nowy"
    done
    LC_ALL=C sort -o "$STAN" "$STAN.nowy"
    rm -f "$STAN.nowy"
    ;;
*) blad "nieznane polecenie „$1”" ;;
esac
