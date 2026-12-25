#!/bin/bash
# Robot aplikacji ze Sklepu (0.25.0, ADR 0094): nowe pakiety warstw aplikacji ze Sklepu — bez nowej wersji K1. Uruchamia
# go .github/workflows/robot-aplikacje.yml (raz dziennie, na main), człowiek może też: scripts/robot-aplikacje.sh.
#   1. scripts/odswiez-strefe.py --tylko-aplikacje — tabela pakietów każdej aplikacji (strefy/<aplikacja>.txt) na obrazie
#      bazowym z strefy/baza.txt (podpis InRelease Debiana; zależność od bazy z warunkiem wersji sprawdzona na wersji
#      z bazy — warstwa nie może chcieć nowszej bazy niż ta, którą K1 już ma);
#   2. tabela zmieniona (nie tylko wiersz migawki) → nowa wersja aplikacji: scripts/wersje-aplikacji.py --nowa (PATCH + 1;
#      PATCH 255 — błąd, następną wersję wybiera człowiek);
#   3. błąd jednej aplikacji → jej tabela bez zmian, aplikacje_blad=1 i build/robot-aplikacje.md (treść Issue); reszta
#      idzie dalej.
# Zmienia wyłącznie: strefy/<aplikacja>.txt, strefy/sklep.txt (robot-aplikacje.yml to sprawdza). VERSION i CHANGELOG.md —
# nigdy (wersje aplikacji są w strefy/sklep.txt; obraz i wpis katalogu robi .github/workflows/sklep.yml).
# Wynik (dla robot-aplikacje.yml, także w $GITHUB_OUTPUT, gdy jest): co=nic|zmiana, galaz=…, tytul=…, a przy zmianie
# build/robot-aplikacje-opis.md (opis PR-a: aplikacje, wersje, liczba zmienionych pakietów).
set -eu
REPO=$(cd "$(dirname "$0")/.." && pwd)
cd "$REPO"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir -p build
WYJ=${GITHUB_OUTPUT:-/dev/null}
wyjscie() { echo "$1"; echo "$1" >> "$WYJ"; }
pakiety() { grep -v '^#' "$1" | LC_ALL=C sort; }

APLIKACJE=$(python3 -I scripts/odswiez-strefe.py --aplikacje)
for a in $APLIKACJE; do cp "strefy/$a.txt" "$T/$a.txt"; done
: > "$T/bledy.txt"
python3 -I scripts/odswiez-strefe.py --tylko-aplikacje --bledy-aplikacji "$T/bledy.txt" >/dev/null

ZMIANY= OPISY= OPISY_EN=
for a in $APLIKACJE; do
    if diff <(pakiety "$T/$a.txt") <(pakiety "strefy/$a.txt") >/dev/null 2>&1; then
        cp "$T/$a.txt" strefy/ # only the snapshot line moved: nothing new
        continue
    fi
    N=$(diff <(pakiety "$T/$a.txt") <(pakiety "strefy/$a.txt") | grep -c '^>' || true)
    if ! W=$(python3 -I scripts/wersje-aplikacji.py --nowa "$a" 2>"$T/nowa.txt"); then
        cp "$T/$a.txt" strefy/
        printf '%s\t%s\n' "$a" "$(cat "$T/nowa.txt")" >> "$T/bledy.txt"
        continue
    fi
    W=${W#* }
    ZMIANY="${ZMIANY:+$ZMIANY-}$a-$W"
    OPISY="${OPISY:+$OPISY
}- **$a $W** — biblioteki z Debiana 13: poprawki bezpieczeństwa (pakietów zmienionych: $N)."
    OPISY_EN="${OPISY_EN:+$OPISY_EN
}- **$a $W**: security fixes in libraries from Debian 13 (packages changed: $N)."
done

if [ -s "$T/bledy.txt" ]; then
    wyjscie "aplikacje_blad=1"
    wyjscie "aplikacje_tytul=Robot Store: a table was not refreshed ($(cut -f1 "$T/bledy.txt" | sort -u | paste -sd ',' | sed 's/,/, /g'))"
    { echo "The Store robot (ADR 0094) could not refresh the package tables of these apps. Their tables and versions stay as they"
      echo "were, the rest went on. A table that waits for a new base image (“czeka na nowy obraz bazowy”) is refreshed after the"
      echo "next release of the K1 robot with a newer base; otherwise look at the roots of the app in \`scripts/odswiez-strefe.py\`"
      echo "(APLIKACJE) and at its package in Debian 13."; echo
      while IFS=$'\t' read -r a powod; do echo "- \`strefy/$a.txt\`: $powod"; done < "$T/bledy.txt"
      echo; echo "### Po polsku"; echo
      echo "Robot aplikacji (ADR 0094) nie odświeżył tabeli pakietów tych aplikacji ze Sklepu — ich tabele i wersje zostały"
      echo "bez zmian, reszta poszła dalej (spis wyżej)."
      echo "Co zrobić: „czeka na nowy obraz bazowy” mija samo po wydaniu robota K1 z nowszą bazą; inaczej sprawdzić"
      echo "korzenie aplikacji w \`scripts/odswiez-strefe.py\` (APLIKACJE) i paczkę w Debianie 13."
    } > build/robot-aplikacje.md
fi

if [ -z "$ZMIANY" ]; then
    wyjscie "co=nic"
    exit 0
fi
{ echo "Store robot (ADR 0094): new versions of apps, without a new version of K1:"; echo
  echo "$OPISY_EN"; echo
  echo "Only package tables and \`strefy/sklep.txt\` changed. After the merge the workflow “Store apps” builds the images and adds"
  echo "them to the Store catalog (the release k1-sklep); K1 downloads them in the background."
} > build/robot-aplikacje-opis-en.md
{ echo "Robot aplikacji ze Sklepu (ADR 0094) — nowe wersje aplikacji, bez nowej wersji K1:"; echo
  echo "$OPISY"; echo
  echo "Zmienione tylko tabele pakietów i \`strefy/sklep.txt\`. Po scaleniu workflow „Store apps” buduje obrazy"
  echo "i dopisuje je do katalogu Sklepu (wydanie k1-sklep) — K1 pobiera je sam, w tle."
} > build/robot-aplikacje-opis.md
wyjscie "co=zmiana"
wyjscie "galaz=robot/aplikacje-$ZMIANY"
wyjscie "tytul=Robot Store: $(echo "$OPISY_EN" | sed -n 's/^- \*\*\([^*]*\)\*\*.*/\1/p' | paste -sd ';' | sed 's/;/; /g')"
