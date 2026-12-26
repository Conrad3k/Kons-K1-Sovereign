#!/bin/bash
# Robot aktualizacji (0.10.5 krok 3, ADR 0047): co nowego w jądrze Linux i w przeglądarce strefy. Uruchamia go
# .github/workflows/robot.yml (raz dziennie), człowiek może też: scripts/robot.sh — w bieżącym drzewie.
#   (a) jądro: kernel.org/releases.json — najnowsza wersja tej samej linii; nowsza linia długoterminowa („longterm”, T11)
#       tylko gdy ROBOT_NOWA_LINIA=1 (robot.yml: 7 dni spokoju po ostatnim wydaniu robota) i gdy porównanie konfiguracji
#       (scripts/porownaj-jadro.sh, T19) nie ma pytań; suma z sha256sums.asc, którego podpis sprawdza gpg kluczami
#       z jadro/klucze/ (T8) → jadro/wersja.env;
#   (a2) mikrokod Intela (0.31.0, ADR 0119): scripts/odswiez-strefe.py --mikrokod (podpis InRelease Debiana) → wiersze
#       K1_MIKROKOD_* w jadro/wersja.env; mikrokod AMD przychodzi z linux-firmware i zmienia go człowiek;
#   (b) przeglądarka: scripts/odswiez-strefe.py (podpis InRelease Debiana) → strefy/baza.txt (obraz bazowy stref, od
#       0.14.0 krok 1) i strefy/przegladarka.txt (warstwa przeglądarki);
#   (c) coś nowego → VERSION +1 PATCH, wpis w CHANGELOG.md ze znacznikiem robota (K1 pokazuje swoje stałe zdanie, D13).
#   (b2) aplikacje ze Sklepu: od 0.25.0 (ADR 0094) mają własne wersje i własnego robota (scripts/robot-aplikacje.sh,
#       .github/workflows/robot-aplikacje.yml) — tu ich tabele (strefy/<aplikacja>.txt) zmieniają się tylko razem
#       z nową zgodnością obrazu bazowego (nowy albo usunięty pakiet bazy, ADR 0073): zmieniona tabela → nowa wersja
#       aplikacji (scripts/wersje-aplikacji.py --nowa → strefy/sklep.txt); błąd jednej → aplikacje_blad=1
#       i build/robot-aplikacje.md (Issue), reszta idzie dalej; obrazy dla nowej zgodności buduje sklep.yml po scaleniu;
# Zmienia wyłącznie: jadro/wersja.env, strefy/baza.txt, strefy/przegladarka.txt, tabele aplikacji ze Sklepu
# (strefy/<aplikacja>.txt) i ich wersje (strefy/sklep.txt), VERSION, CHANGELOG.md (robot.yml to sprawdza, T8).
# Wynik (dla robot.yml, także w $GITHUB_OUTPUT, gdy jest): co=nic|zmiana|pytanie, tytul=…, galaz=…, a przy „pytanie”
# plik build/robot-pytanie.md (treść Issue: czego robot nie umie rozstrzygnąć sam). Kod ≠ 0: błąd źródła (zła suma,
# zły podpis) — robot.yml zakłada Issue.
set -eu
REPO=$(cd "$(dirname "$0")/.." && pwd)
cd "$REPO"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir -p build
WYJ=${GITHUB_OUTPUT:-/dev/null}
wyjscie() { echo "$1"; echo "$1" >> "$WYJ"; }
. jadro/wersja.env
STARA=$K1_JADRO_WERSJA
LINIA=${STARA%.*}
pobierz() { curl -fsSL --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 1800 -o "$2" "$1"; }

# --- (a) the kernel ---
pobierz "${ROBOT_RELEASES_URL:-https://www.kernel.org/releases.json}" "$T/releases.json"
NOWA=$(python3 -I - "$T/releases.json" "$LINIA" "${ROBOT_NOWA_LINIA:-0}" <<'PY'
import json, sys
r = json.load(open(sys.argv[1]))["releases"]
linia, nowa_linia = sys.argv[2], sys.argv[3] == "1"
def w(v): return tuple(int(x) for x in v.split("."))
ta = [x["version"] for x in r if x["moniker"] in ("stable", "longterm") and x["version"].rsplit(".", 1)[0] == linia]
lt = [x["version"] for x in r if x["moniker"] == "longterm" and w(x["version"].rsplit(".", 1)[0]) > w(linia)]
kand = sorted(ta, key=w)[-1:]
if nowa_linia and lt:
    kand = [sorted(lt, key=w)[-1]]
print(kand[0] if kand else "")
PY
)
[ -n "$NOWA" ] || NOWA=$STARA
ZMIANY= OPISY= OPISY_EN= PYTANIE= # OPISY_EN: the same lines in English — the first part of the entry (the owner's decision, 2026-12-25)
if [ "$NOWA" != "$STARA" ] && python3 -I -c 'import sys; a,b=(tuple(map(int,x.split("."))) for x in sys.argv[1:]); sys.exit(0 if b>a else 1)' "$STARA" "$NOWA"; then
    GLOWNA=${NOWA%%.*}
    URL=https://cdn.kernel.org/pub/linux/kernel/v$GLOWNA.x
    pobierz "$URL/sha256sums.asc" "$T/sha256sums.asc"
    export GNUPGHOME="$T/gpg"; mkdir -m 700 "$GNUPGHOME"
    gpg -q --import jadro/klucze/*.asc 2>/dev/null
    gpg -q --decrypt "$T/sha256sums.asc" > "$T/sumy" 2>/dev/null || true
    gpg -q --status-fd 3 --verify "$T/sha256sums.asc" 3> "$T/status" 2>/dev/null || true
    grep -qE '^\[GNUPG:\] VALIDSIG (647F28654894E3BD457199BE38DBBDC86092693E|B8868C80BA62A1FFFAF5FDA9632D3A06589DA6B1) ' "$T/status" ||
        { echo "robot: sha256sums.asc z $URL bez ważnego podpisu kluczem z jadro/klucze/" >&2; exit 3; }
    SUMA=$(awk -v p="linux-$NOWA.tar.xz" '$2 == p { print $1 }' "$T/sumy")
    echo "$SUMA" | grep -qE '^[0-9a-f]{64}$' || { echo "robot: brak sumy linux-$NOWA.tar.xz w podpisanym sha256sums.asc" >&2; exit 3; }
    if [ "${NOWA%.*}" != "$LINIA" ]; then # a new line: the configuration compared first (T19)
        pobierz "$URL/linux-$NOWA.tar.xz" "$T/nowe.tar.xz"
        echo "$SUMA  $T/nowe.tar.xz" | sha256sum -c --quiet - || { echo "robot: zła suma linux-$NOWA.tar.xz" >&2; exit 3; }
        mkdir "$T/zr" && tar -C "$T/zr" -xf "$T/nowe.tar.xz"
        { scripts/porownaj-jadro.sh "$T/zr/linux-$NOWA" "${ROBOT_STARY_CONFIG:-build/wynik/jadro.config}" \
              "${ROBOT_FRAGMENT:-build/jadro-fragment.config}" jadro/k1-odrzucone.txt &&
          scripts/porownaj-jadro.sh "$T/zr/linux-$NOWA" "${ROBOT_STARY_STREFY:-build/wynik/strefa-jadro.config}" \
              jadro/strefa.config jadro/strefa-odrzucone.txt; } > "$T/porownanie" 2>&1 || PYTANIE=jadro
    fi
    if [ -z "$PYTANIE" ]; then
        sed -i "s|^K1_JADRO_WERSJA=.*|K1_JADRO_WERSJA=$NOWA|; s|^K1_JADRO_SHA256=.*|K1_JADRO_SHA256=$SUMA|; s|^K1_JADRO_URL=.*|K1_JADRO_URL=$URL|" \
            jadro/wersja.env
        ZMIANY="jadro-$NOWA"
        if [ "${NOWA%.*}" != "$LINIA" ]; then
            OPISY="- **Jądro Linux ${NOWA%.*} — nowa linia długoterminowa** ($NOWA; było $STARA). Opcje konfiguracji porównane (scripts/porownaj-jadro.sh): bez nowych pytań.
<!-- k1: nowa linia jądra -->"
            OPISY_EN="- **Linux kernel ${NOWA%.*}, a new long-term line** ($NOWA, was $STARA). Its options were compared: no new questions."
        else
            OPISY="- **Jądro Linux $NOWA** — poprawki bezpieczeństwa i błędów (było $STARA)."
            OPISY_EN="- **Linux kernel $NOWA**: security and bug fixes (was $STARA)."
        fi
    else
        { echo "The robot does not move to Linux $NOWA by itself (a new line, was $STARA): the comparison of the options (T19) found"
          echo "some to decide. Each goes into the fragment (\`jadro/k1.config\` / \`jadro/strefa.config\`) or onto the list of rejected"
          echo "ones (\`jadro/k1-odrzucone.txt\` / \`jadro/strefa-odrzucone.txt\`, with the reason). The next run of the robot goes on."
          echo; echo "### Po polsku"; echo
          echo "Robot nie przechodzi sam na jądro Linux $NOWA (nowa linia, było $STARA): porównanie konfiguracji (T19)"
          echo "znalazło opcje do rozstrzygnięcia — każdą do fragmentu (\`jadro/k1.config\` / \`jadro/strefa.config\`) albo"
          echo "do listy odrzuconych (\`jadro/k1-odrzucone.txt\` / \`jadro/strefa-odrzucone.txt\`, z powodem). Następny bieg robota"
          echo "ruszy dalej. Wynik \`scripts/porownaj-jadro.sh\`:"; echo; echo '```'; cat "$T/porownanie"; echo '```'; } > build/robot-pytanie.md
    fi
fi

# T20 (0.10.5 step 7): K1 may be on a short line (stable, not longterm — 7.3 since 0.10.5). When it ends (end of life)
# and no longterm line as new as it exists, the robot does not pick a short line itself: an Issue for a person.
if [ -z "$PYTANIE" ] && [ "$NOWA" = "$STARA" ] && python3 -I - "$T/releases.json" "$LINIA" <<'PY'
import json, sys
r = json.load(open(sys.argv[1]))["releases"]
def w(v): return tuple(int(x) for x in v.split("."))
linia = sys.argv[2]
ta = [x for x in r if x["moniker"] in ("stable", "longterm") and x["version"].rsplit(".", 1)[0] == linia]
lt = [x for x in r if x["moniker"] == "longterm" and w(x["version"].rsplit(".", 1)[0]) >= w(linia)]
sys.exit(0 if all(x.get("iseol") for x in ta) and not lt else 1)
PY
then
    PYTANIE=linia
    wyjscie "pytanie_tytul=Robot: the kernel line $LINIA reaches its end of life, the next one is to be chosen"
    { echo "The Linux line $LINIA K1 is on ($STARA) reaches its end of life on kernel.org, and there is no newer long-term line"
      echo "yet. The robot does not choose a short line itself (T20): a person or an assistant moves K1 to the newest stable line"
      echo "as jadro/README.md says (the options compared, the full tests)."; echo; echo "### Po polsku"; echo
      echo "Linia jądra Linux $LINIA, na której jest K1 ($STARA), kończy wsparcie na kernel.org, a nowszej linii"
      echo "długoterminowej jeszcze nie ma. Robot sam linii krótkiej nie wybiera (T20, plan 0.10.5): przejście na najnowszą"
      echo "stabilną linię robi człowiek albo asystent według jadro/README.md (porównanie konfiguracji, pełne testy)."; } > build/robot-pytanie.md
fi

# --- (a2) Intel's microcode (0.31.0, ADR 0119): Debian's package intel-microcode; an error here never holds the kernel ---
MIKROKOD=$(. jadro/wersja.env; echo "${K1_MIKROKOD_WERSJA:-}")
if [ -n "$MIKROKOD" ]; then
    if python3 -I scripts/odswiez-strefe.py --mikrokod; then
        NOWY_MIKROKOD=$(. jadro/wersja.env; echo "$K1_MIKROKOD_WERSJA")
        if [ "$NOWY_MIKROKOD" != "$MIKROKOD" ]; then
            ZMIANY="${ZMIANY:+$ZMIANY-}mikrokod"
            DATA=$(echo "$NOWY_MIKROKOD" | sed -n 's/^[0-9]*\.\([0-9]\{4\}\)\([0-9]\{2\}\)\([0-9]\{2\}\).*/\1-\2-\3/p')
            OPISY="${OPISY:+$OPISY
}- **Mikrokod procesorów Intela** (${DATA:-$NOWY_MIKROKOD}) — poprawki błędów i luk w samym procesorze, bez czekania na BIOS."
            OPISY_EN="${OPISY_EN:+$OPISY_EN
}- **Intel processor microcode** (${DATA:-$NOWY_MIKROKOD}): fixes for errors and holes in the processor itself, without waiting for the BIOS."
        fi
    else
        echo "::warning title=Intel microcode::the package intel-microcode could not be checked in Debian 13, K1 keeps $MIKROKOD"
    fi
fi

# --- (b) the browser's packages: the base image's and the browser layer's tables (0.14.0 step 1) ---
ZGODNOSC=$(python3 -I scripts/zgodnosc-bazy.py)
cp strefy/baza.txt "$T/baza.txt"
cp strefy/przegladarka.txt "$T/przegladarka.txt"
APLIKACJE=$(python3 -I scripts/odswiez-strefe.py --aplikacje)
for a in $APLIKACJE; do cp "strefy/$a.txt" "$T/$a.txt"; done
: > "$T/bledy-aplikacji.txt"
python3 -I scripts/odswiez-strefe.py --bledy-aplikacji "$T/bledy-aplikacji.txt" >/dev/null
pakiety() { cat "$1/baza.txt" "$1/przegladarka.txt" | grep -v '^#' | LC_ALL=C sort; }
if diff <(pakiety "$T") <(pakiety strefy) >/dev/null 2>&1; then
    cp "$T/baza.txt" "$T/przegladarka.txt" strefy/ # only the snapshot lines moved: nothing new
else
    FF=$(awk '$1 == "firefox-esr" { print $2 }' strefy/przegladarka.txt)
    FF_STARY=$(awk '$1 == "firefox-esr" { print $2 }' "$T/przegladarka.txt")
    N=$(diff <(pakiety "$T") <(pakiety strefy) | grep -c '^>' || true)
    ZMIANY="${ZMIANY:+$ZMIANY-}przegladarka"
    if [ "$FF" != "$FF_STARY" ]; then
        OPISY="${OPISY:+$OPISY
}- **Przeglądarka: Firefox ESR $FF** i biblioteki z Debiana 13 — poprawki bezpieczeństwa (pakietów zmienionych: $N)."
        OPISY_EN="${OPISY_EN:+$OPISY_EN
}- **Browser: Firefox ESR $FF** and libraries from Debian 13: security fixes (packages changed: $N)."
    else
        OPISY="${OPISY:+$OPISY
}- **Przeglądarka:** biblioteki z Debiana 13 — poprawki bezpieczeństwa (pakietów zmienionych: $N)."
        OPISY_EN="${OPISY_EN:+$OPISY_EN
}- **Browser:** libraries from Debian 13: security fixes (packages changed: $N)."
    fi
fi

# --- (b2) the applications from the Sklep (0.25.0, ADR 0094): their own versions and their own robot
# (scripts/robot-aplikacje.sh) — a release of K1 does not carry them. Their tables follow the base only when its
# compatibility changes (a new or removed package of the base, ADR 0073): a layer is built on it. Then each changed table
# gets a new version of its application, and sklep.yml (dispatched by robot.yml after the merge) builds the images for the
# new compatibility; the catalog keeps the earlier ones for K1 that has not updated yet. An error of one is an Issue ---
if [ "$ZGODNOSC" = "$(python3 -I scripts/zgodnosc-bazy.py)" ]; then
    for a in $APLIKACJE; do cp "$T/$a.txt" strefy/; done # the applications' robot refreshes them
    : > "$T/bledy-aplikacji.txt"
else
    for a in $APLIKACJE; do
        if diff <(grep -v '^#' "$T/$a.txt" | LC_ALL=C sort) <(grep -v '^#' "strefy/$a.txt" | LC_ALL=C sort) >/dev/null 2>&1; then
            cp "$T/$a.txt" strefy/ # only the snapshot line moved
        elif ! python3 -I scripts/wersje-aplikacji.py --nowa "$a" >/dev/null 2>"$T/nowa.txt"; then
            cp "$T/$a.txt" strefy/
            printf '%s\t%s\n' "$a" "$(cat "$T/nowa.txt")" >> "$T/bledy-aplikacji.txt"
        else
            ZMIANY="${ZMIANY:+$ZMIANY-}$a"
        fi
    done
    OPISY="${OPISY:+$OPISY
}- **Aplikacje ze Sklepu:** nowe obrazy dla nowego obrazu bazowego — K1 pobierze je sam, w tle."
    OPISY_EN="${OPISY_EN:+$OPISY_EN
}- **Store apps:** new images for the new base image. K1 downloads them in the background."
fi
if [ -s "$T/bledy-aplikacji.txt" ]; then
    wyjscie "aplikacje_blad=1"
    wyjscie "aplikacje_tytul=Robot: the table of a Store app was not refreshed ($(cut -f1 "$T/bledy-aplikacji.txt" | paste -sd ',' | sed 's/,/, /g'))"
    { echo "The robot could not refresh the package tables of these Store apps (ADR 0064 pkt 6). The rest of the release goes on,"
      echo "their tables stay as they were. Look at the roots of the app in \`scripts/odswiez-strefe.py\` (APLIKACJE) and at its"
      echo "package in Debian 13."; echo
      while IFS=$'\t' read -r a powod; do echo "- \`strefy/$a.txt\`: $powod"; done < "$T/bledy-aplikacji.txt"
      echo; echo "### Po polsku"; echo
      echo "Robot nie odświeżył tabeli pakietów tych aplikacji ze Sklepu (ADR 0064 pkt 6 — reszta wydania idzie dalej, ich tabele"
      echo "zostały bez zmian; spis wyżej)."
      echo "Co zrobić: sprawdzić korzenie aplikacji w \`scripts/odswiez-strefe.py\` (APLIKACJE) i paczkę w Debianie 13."
    } > build/robot-aplikacje.md
fi

# --- (c) a new PATCH version ---
if [ -z "$ZMIANY" ]; then
    wyjscie "co=$([ -n "$PYTANIE" ] && echo pytanie || echo nic)"
    exit 0
fi
# 0.22.0 step 7 (ADR 0090 pkt 5, D6): next free PATCH in Main's MINOR across tags, main and beta
NW=$(sh "$REPO/scripts/nastepna-wersja.sh")
echo "$NW" > VERSION
DZIS=$(date -u +%Y-%m-%d)
python3 -I - CHANGELOG.md "$NW" "$DZIS" "$OPISY" "$OPISY_EN" <<'PY'
import sys
p, w, d, opisy, opisy_en = sys.argv[1:6]
s = open(p, encoding="utf-8").read()
i = s.index("\n## [")
wpis = (f"\n## [{w}] — {d}\n\n**Fixes** (robot): new versions of what K1 takes from elsewhere. K1's own code is unchanged.\n\n"
        f"### Changed\n{opisy_en}\n\n### Po polsku\n\n<!-- k1: poprawki -->\n**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.\n\n"
        f"### Zmienione\n{opisy}\n")
open(p, "w", encoding="utf-8").write(s[:i] + wpis + s[i:])
PY
wyjscie "co=$([ -n "$PYTANIE" ] && echo pytanie-i-zmiana || echo zmiana)"
wyjscie "galaz=robot/$ZMIANY-$NW"
# the title of the PR and of the commit on main — also of their runs in Actions: in English (0.30.0)
wyjscie "tytul=Robot: $(echo "$OPISY_EN" | sed -n 's/^- \*\*\([^*]*\)\*\*.*/\1/p' | sed 's/:$//' | paste -sd ';' | sed 's/;/; /g') (K1 $NW)"
wyjscie "wersja=$NW"
