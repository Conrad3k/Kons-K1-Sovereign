#!/bin/sh
# Synchronizacja gałęzi roboczej Bety z Główną na start sesji (0.22.0 krok 7, ADR 0090 pkt 3, D6):
#
#   scripts/synchronizuj-bete.sh <GAŁĄŹ_ROBOCZA>
#
# Tworzy (albo przestawia) gałąź roboczą od origin/beta i scala w nią origin/main:
#   - gdy main jest już w becie: nic do scalania;
#   - gdy konflikty dotyczą tylko VERSION i/lub CHANGELOG.md: rozstrzyga je scripts/scal-galezie.py
#     (większy numer wersji; wpisy obu gałęzi po kolei numerów) i tworzy commit scalenia;
#   - gdy konflikt jest w jakimkolwiek innym pliku: zatrzymuje się (kod 1) i wypisuje pliki do rozstrzygnięcia ręcznie.
# Zdalne repozytorium: K1_ZDALNE (domyślnie origin). Test: testy/host/test_synchronizacja.sh.
set -eu
REPO=$(cd "$(dirname "$0")/.." && pwd)
ZDALNE=${K1_ZDALNE:-origin}
blad() { printf '[k1] BŁĄD: %s\n' "$*" >&2; exit 1; }

[ $# -eq 1 ] && [ -n "$1" ] || blad "użycie: scripts/synchronizuj-bete.sh <gałąź-robocza>"
GALAZ=$1
case "$GALAZ" in
main | beta) blad "nie pisz wprost na gałąź $GALAZ — podaj własną gałąź roboczą (np. claude/…, codex/…, agent/…)" ;;
esac

cd "$REPO"
[ -z "$(git status --porcelain)" ] || blad "drzewo robocze ma niezapisane zmiany — zapisz je albo wyczyść przed synchronizacją"

git fetch -q "$ZDALNE" main || blad "nie mogę pobrać gałęzi main z $ZDALNE"
git fetch -q "$ZDALNE" beta 2>/dev/null || blad "brak gałęzi beta w $ZDALNE (otwarcie Bety: krok 9 planu 0.22.0)"

git checkout -q -B "$GALAZ" "$ZDALNE/beta"
if git merge-base --is-ancestor "$ZDALNE/main" HEAD; then
    printf '[k1] %s: już aktualna względem %s/main (od %s/beta)\n' "$GALAZ" "$ZDALNE" "$ZDALNE"
    exit 0
fi

if git merge -q --no-edit -m "sync: merge main into beta" "$ZDALNE/main" >/dev/null 2>&1; then
    printf '[k1] %s: scalono %s/main bez konfliktów (VERSION=%s)\n' "$GALAZ" "$ZDALNE" "$(cat VERSION)"
    exit 0
fi

KONFLIKTY=$(git diff --name-only --diff-filter=U)
INNE=$(printf '%s\n' "$KONFLIKTY" | grep -vxE 'VERSION|CHANGELOG\.md' || true)
if [ -n "$INNE" ]; then
    printf '[k1] KONFLIKT poza VERSION i CHANGELOG.md — rozstrzygnij ręcznie przed commitem:\n' >&2
    printf '%s\n' "$INNE" | sed 's/^/  /' >&2
    exit 1
fi

T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

if printf '%s\n' "$KONFLIKTY" | grep -qx 'VERSION'; then
    git show :2:VERSION > "$T/v.2"
    git show :3:VERSION > "$T/v.3"
    python3 -I "$REPO/scripts/scal-galezie.py" version "$T/v.2" "$T/v.3" "$REPO/VERSION"
    git add VERSION
fi

if printf '%s\n' "$KONFLIKTY" | grep -qx 'CHANGELOG.md'; then
    git show :2:CHANGELOG.md > "$T/c.2"
    git show :3:CHANGELOG.md > "$T/c.3"
    if git show :1:CHANGELOG.md > "$T/c.1" 2>/dev/null; then
        python3 -I "$REPO/scripts/scal-galezie.py" changelog --baza "$T/c.1" "$T/c.2" "$T/c.3" "$REPO/CHANGELOG.md"
    else
        python3 -I "$REPO/scripts/scal-galezie.py" changelog "$T/c.2" "$T/c.3" "$REPO/CHANGELOG.md"
    fi
    git add CHANGELOG.md
fi

POZOSTALE=$(git diff --name-only --diff-filter=U)
[ -z "$POZOSTALE" ] || blad "zostały nierozstrzygnięte konflikty: $POZOSTALE"

git commit -q -m "sync: merge main into beta"
printf '[k1] %s: scalono %s/main (VERSION=%s, CHANGELOG połączony)\n' "$GALAZ" "$ZDALNE" "$(cat VERSION)"
