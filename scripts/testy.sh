#!/bin/sh
# Wszystkie testy K1 (to uruchamia CI). Kod wyjścia 0 = wszystko zaliczone.
# Najpierw test-m1 (host: ASan/UBSan, fuzzing; obraz testowy w QEMU), potem testy pulpitu, sprzętu
# i instalatora. Te ostatnie są od siebie niezależne (osobne logi, gniazda i obrazy dysków): z KVM
# (CI) idą równolegle, po tyle naraz, ile procesorów (0.11.1), bez KVM (emulacja zajmuje cały procesor) — po kolei. Ręcznie:
#   K1_TESTY_ROWNOLEGLE=1 scripts/testy.sh    (wymuś równolegle)   =0 (wymuś po kolei)   K1_TESTY_NARAZ=N (ile naraz)
#   K1_TESTY_TYLKO="test-strefa" scripts/testy.sh   (tylko te, bez test-m1 — szukanie błędu; przed scaleniem zawsze
#   pełny komplet)
# Przeglądarki (Firefox w strefie) nie testuje żaden test QEMU — od 0.10.1 sprawdza ją właściciel na sprzęcie (jego
# decyzja z 2026-11-17, AGENTS.md); jej części K1 — test-strefa i testy na hoście, Firefox na hoście — scripts/stanowisko.sh.
# Na końcu — podsumowanie: każdy test QEMU w jednym wierszu (czas, wynik, ile uwag). Test, który padł w biegu
# równoległym, idzie na końcu jeszcze raz, sam (0.28.5) — tylko dla rozpoznania: „sam przechodzi” znaczy obciążenie albo
# wyścig, „sam też pada” — błąd albo nieaktualny test. Wyniku to NIE zmienia: wyścig w K1 (np. klient, który ruszał przed
# ustawieniami, PR #140) też „sam przechodził”. Logi pierwszego biegu zostają w build/testy/pierwszy/.
. "$(dirname "$0")/wspolne.sh"
r=0 START=$(date +%s)
[ -n "${K1_TESTY_TYLKO:-}" ] || "$K1_REPO/scripts/test-m1.sh" || r=1

ROWNOLEGLE=${K1_TESTY_ROWNOLEGLE:-}
if [ -z "$ROWNOLEGLE" ]; then
    if [ -w /dev/kvm ]; then ROWNOLEGLE=1; else ROWNOLEGLE=0; fi
fi
# The longest first: with a few at a time the whole set ends soonest that way (the times: the summary at the end). Three
# share port 8443 (serwer_8443 in wspolne.sh) and stand apart, so they do not wait on each other: test-aktualizacja-siec,
# test-powrot, test-sklep — the last one far from the end: it takes 5 minutes, alone at the end the other processors idled.
TESTY="test-aktualizacja-siec test-most test-strefa test-pobrane test-pliki test-m4 test-skala test-powitanie test-jezyk test-wzorce test-powrot test-jasnosc test-sen test-dzwiek test-karta-dzwieku test-bluetooth test-powiadomienia test-muzyka test-pendrive test-pendrive-otwieranie test-pendrive-zapis test-karta-sd test-zgodnosc test-dokumenty test-sklep test-m5f test-awaria-zapisu test-obok test-ratunek test-wydanie test-m6 test-wifi test-skarbiec test-siec test-m5 test-moduly test-tpm"
[ -z "${K1_TESTY_TYLKO:-}" ] || TESTY=$K1_TESTY_TYLKO
# How many at once: as many as the processors (each QEMU has 2 of them, zones run nested inside): all 14 at once on
# the 4 processors of a GitHub runner (0.11.1, PR Kons-OS#207) slowed everything down sevenfold — zones missed their times,
# and twice the runner itself went down without a log (exit 143). K1_TESTY_NARAZ=N to choose.
NARAZ=${K1_TESTY_NARAZ:-$(nproc 2>/dev/null || echo 2)}
[ "$NARAZ" -ge 1 ] 2>/dev/null || NARAZ=1
WYJ=$K1_BUDOWA/testy/rownolegle
mkdir -p "$WYJ"
PADLY= SPIS=$WYJ/podsumowanie
: > "$SPIS"
zapisz_wynik() { # $1 — test, $2 — its exit code, $3 — when it started: a line of the summary
    if [ "$2" -eq 0 ]; then w=OK; else w=BŁĄD r=1 PADLY="$PADLY $1"; fi
    printf '[k1]   %-24s %4d s  %s%s\n' "$1" $(( $(date +%s) - $3 )) "$w" \
        "$(grep -c '^  \[uwaga\]' "$WYJ/$1.txt" | sed 's/^0$//; s/^\(..*\)$/, uwag: \1/')" >> "$SPIS"
}
zyje() { # the test's process still runs (not gone, not a zombie waiting to be collected)
    s=$(cut -d' ' -f3 "/proc/$1/stat" 2>/dev/null) && [ "$s" != Z ]
}
if [ "$ROWNOLEGLE" = 1 ]; then
    info "testy pulpitu, sprzętu i instalatora — po $NARAZ naraz ($TESTY)"
    czeka=$TESTY biegnie= od=$(date +%s) znak=$(date +%s)
    while [ -n "$czeka" ] || [ -n "$biegnie" ]; do
        # start new ones while there is room
        while [ -n "$czeka" ] && [ $(echo $biegnie | wc -w) -lt "$NARAZ" ]; do
            t=${czeka%% *}
            [ "$t" = "$czeka" ] && czeka= || czeka=${czeka#* }
            "$K1_REPO/scripts/$t.sh" > "$WYJ/$t.txt" 2>&1 &
            biegnie="$biegnie $t:$!:$(date +%s)"
        done
        sleep 2
        # collect the ended ones: their result and output now
        dalej=
        for tp in $biegnie; do
            t=${tp%%:*} p=${tp#*:} kod=0
            if zyje "${p%:*}"; then
                dalej="$dalej $tp"
            else
                wait "${p%:*}" || kod=$?
                cat "$WYJ/$t.txt"
                zapisz_wynik "$t" $kod "${p#*:}"
            fi
        done
        biegnie=$dalej
        # A sign of life every minute (live on the CI run's page): which tests run and which wait (CI run 125)
        if [ $(( $(date +%s) - znak )) -ge 60 ] && [ -n "$biegnie" ]; then
            znak=$(date +%s)
            trwa=
            for tp in $biegnie; do trwa="$trwa ${tp%%:*}"; done
            echo "[k1] trwa ($(( (znak - od) / 60 )) min):$trwa${czeka:+ (czekają: $(echo $czeka | wc -w))}"
        fi
    done
else
    for t in $TESTY; do
        od=$(date +%s) kod=0
        { "$K1_REPO/scripts/$t.sh" 2>&1 && echo 0 > "$WYJ/kod" || echo 1 > "$WYJ/kod"; } | tee "$WYJ/$t.txt"
        read -r kod < "$WYJ/kod"
        zapisz_wynik "$t" "$kod" "$od"
    done
fi
# The failed ones once more, one at a time: at most three (more — not chance), while there is time (k1.yml: 60 minutes)
if [ "$ROWNOLEGLE" = 1 ] && [ -n "$PADLY" ] && [ "$(echo $PADLY | wc -w)" -le 3 ]; then
    info "padły:$PADLY — jeszcze raz, po jednym (dla rozpoznania; wynik zostaje: BŁĄD)"
    rm -rf "$K1_BUDOWA/testy/pierwszy" && mkdir -p "$K1_BUDOWA/testy/pierwszy"
    find "$K1_BUDOWA/testy" -maxdepth 1 -type f \( -name '*.log' -o -name '*.png' -o -name '*.stan' \) \
        -exec cp -p {} "$K1_BUDOWA/testy/pierwszy/" \;
    for t in $PADLY; do
        [ $(( $(date +%s) - START )) -lt 2700 ] || { echo "[k1]   $t: bez powtórki (brak czasu)" >> "$SPIS"; continue; }
        if "$K1_REPO/scripts/$t.sh" > "$WYJ/$t-sam.txt" 2>&1; then w="sam przechodzi — obciążenie albo wyścig (także w K1!)"
        else w="sam też pada: $(grep -c '^ *\[BŁĄD\]' "$WYJ/$t-sam.txt") niezaliczonych — błąd albo nieaktualny test"; fi
        echo "[k1]   $t: $w" >> "$SPIS"
    done
fi
info "podsumowanie testów QEMU ($(( ($(date +%s) - START) / 60 )) min z testami na hoście)"
cat "$SPIS"
[ $r -eq 0 ] && info "wszystkie testy zaliczone" || echo "[k1] BŁĄD: część testów nie przeszła"
exit $r
