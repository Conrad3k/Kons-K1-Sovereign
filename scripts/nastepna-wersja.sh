#!/bin/sh
# Następny wolny numer wersji w danym MINOR (0.22.0 krok 6, ADR 0090 pkt 5 — wspólny licznik obu gałęzi):
#
#   scripts/nastepna-wersja.sh [MINOR]     → np. „0.22.4” na wyjściu; MINOR jak „0.22” (domyślnie z VERSION tego drzewa)
#
# Bierze największy PATCH spośród tagów k1-v<MINOR>.* w zdalnym repozytorium i VERSION gałęzi main (Główna) i beta (Beta),
# o ile są w tym MINOR, i dodaje 1. Żadne dwa różne wydania nie dostaną więc tego samego numeru, choć robot wydaje
# z main, a sesje z beta. Gałęzi beta może nie być (przed jej otwarciem) — wtedy liczy się tylko main i tagi.
# Bez tagów i VERSION w tym MINOR: <MINOR>.0. PATCH ponad 255 (limit formatu wersji) — błąd: czas na nowy MINOR.
# Używają: robot (scripts/robot.sh, krok 7), przeniesienie do Głównej i synchronizacja Bety. Zdalne repozytorium:
# K1_ZDALNE (domyślnie origin). Test: testy/host/test_wydania.sh.
set -eu
REPO=$(cd "$(dirname "$0")/.." && pwd)
ZDALNE=${K1_ZDALNE:-origin}
blad() { printf 'nastepna-wersja: %s\n' "$*" >&2; exit 1; }

MINOR=${1:-$(sed -n 's/^\([0-9]*\.[0-9]*\)\.[0-9]*$/\1/p' "$REPO/VERSION")}
printf '%s\n' "$MINOR" | grep -Eqx '[0-9]+\.[0-9]+' || blad "MINOR jak 0.22, nie „$MINOR”"

# PATCH z „X.Y.Z”, gdy X.Y to MINOR (inaczej nic)
WZOR=$(printf '%s' "$MINOR" | sed 's/\./\\./g')
patch() { sed -n "s/^$WZOR\.\([0-9][0-9]*\)$/\1/p"; }

TAGI=$(git -C "$REPO" ls-remote --tags "$ZDALNE" "refs/tags/k1-v$MINOR.*") || blad "nie mogę odczytać tagów z $ZDALNE"
NUMERY=$(printf '%s\n' "$TAGI" | sed -n 's|^[0-9a-f]*[[:space:]]*refs/tags/k1-v\([0-9.]*\)$|\1|p' | patch)
for g in main beta; do
    if git -C "$REPO" fetch -q "$ZDALNE" "+refs/heads/$g:refs/remotes/$ZDALNE/$g" 2>/dev/null; then
        W=$(git -C "$REPO" show "$ZDALNE/$g:VERSION" | tr -d ' \n')
        NUMERY=$(printf '%s\n%s\n' "$NUMERY" "$(printf '%s\n' "$W" | patch)")
    elif [ "$g" = main ]; then
        blad "nie mogę pobrać gałęzi main z $ZDALNE"
    fi
done
NAJ=$(printf '%s\n' "$NUMERY" | grep -E '^[0-9]+$' | sort -n | tail -n 1 || true)
if [ -z "$NAJ" ]; then echo "$MINOR.0"; exit 0; fi
[ "$NAJ" -lt 255 ] || blad "$MINOR.$NAJ to ostatni numer PATCH w $MINOR — następne wydanie to nowy MINOR"
echo "$MINOR.$((NAJ + 1))"
