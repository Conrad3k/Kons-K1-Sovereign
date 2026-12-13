#!/bin/sh
# Sprawdza, czy gałąź Beta nie ma nic ponad Główną (0.22.0 krok 7, ADR 0090 pkt 11, D6):
#
#   scripts/beta-rowna-glownej.sh <STARY_MAIN> <NOWA_WERSJA> [REF_BETA]
#
# Kod 0, gdy:
#   - gałąź REF_BETA (domyślnie origin/beta) istnieje,
#   - NOWA_WERSJA (nowe wydanie Główne robota) jest ściśle nowsza niż VERSION gałęzi Beta,
#   - gałąź Beta nie wprowadza zmian w żadnym pliku poza VERSION i CHANGELOG.md (względem wspólnego przodka
#     ze STARY_MAIN albo bezpośrednio względem STARY_MAIN — stan po otwarciu Bety, przeniesieniu albo wyrzuceniu).
# Wtedy robot po wydaniu Głównym przepisuje ogłoszenie i katalog Bety (narzedzia/wydanie na-bete).
# Kod 1 — Beta ma własne zmiany albo nowszą wersję (albo jeszcze nie istnieje): robot nie rusza k1-galaz-beta.
# Test: testy/host/test_synchronizacja.sh.
set -eu
REPO=$(cd "$(dirname "$0")/.." && pwd)
[ $# -ge 2 ] && [ $# -le 3 ] || { echo "użycie: beta-rowna-glownej.sh STARY_MAIN NOWA_WERSJA [REF_BETA]" >&2; exit 2; }
STARY_MAIN=$1
NOWA_WERSJA=$2
BETA=${3:-origin/beta}

python3 -I - "$REPO" "$STARY_MAIN" "$NOWA_WERSJA" "$BETA" <<'PY'
import re, subprocess, sys

repo, stary, nowa, beta = sys.argv[1:5]


def w(t):
    if not re.match(r"^\d+\.\d+\.\d+$", t):
        sys.exit(1)
    return tuple(int(x) for x in t.split("."))


def git(*args):
    return subprocess.run(
        ["git", "-C", repo, *args],
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
    )


if git("rev-parse", "--verify", "-q", beta).returncode != 0:
    sys.exit(1)
r = git("show", f"{beta}:VERSION")
if r.returncode != 0:
    sys.exit(1)
if w(nowa) <= w(r.stdout.decode("utf-8", "replace").strip()):
    sys.exit(1)

r = git("merge-base", stary, beta)
if r.returncode != 0:
    sys.exit(1)
base = r.stdout.decode().strip()


def roznice(a, b):
    r = git("diff", "--name-only", "-z", "--no-renames", a, b)
    if r.returncode != 0:
        sys.exit(1)
    pliki = [p for p in r.stdout.decode("utf-8", "surrogateescape").split("\0") if p]
    return {p for p in pliki if p not in ("VERSION", "CHANGELOG.md")}


zmienione = roznice(base, beta)
if not zmienione:
    sys.exit(0)
sys.exit(0 if zmienione.isdisjoint(roznice(stary, beta)) else 1)
PY
