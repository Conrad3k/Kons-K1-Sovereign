#!/bin/sh
# Nocny fuzzing (0.31.0): wszystkie parsery z listy FUZZ w Makefile, długo, z zebranym korpusem.
#   scripts/fuzzing-nocny.sh [SEKUNDY]   sekund na parser (domyślnie 300), tyle naraz, ile procesorów
# Jeden zepsuty parser nie zatrzymuje pozostałych. Wynik: build/fuzz-nocny/znalezione.txt (nazwa parsera w wierszu;
# pusty — nic), logi build/fuzz-nocny/<nazwa>.log, wejścia, które psują: build/fuzz-wyniki/. Na końcu korpusy skrócone do
# wejść, które coś wnoszą (libFuzzer -merge), żeby pamięć podręczna Actions nie rosła. Woła go .github/workflows/fuzzing.yml.
set -eu
. "$(dirname "$0")/wspolne.sh"
CZAS=${1:-300}
case "$CZAS" in '' | *[!0-9]*) blad "sekundy na parser: liczba" ;; esac
W=$K1_BUDOWA/fuzz-nocny
NARAZ=$(nproc)
cd "$K1_REPO"
rm -rf "$W" "$K1_BUDOWA/fuzz-wyniki" && mkdir -p "$W"
LISTA=$(make -s BUDOWA="$K1_BUDOWA" spis-fuzzerow)
ILE=$(echo "$LISTA" | wc -w)
info "fuzzing: $ILE parserów, każdy $CZAS s, $NARAZ naraz"
# shellcheck disable=SC2086 # one target per word
make -s -j"$NARAZ" -O BUDOWA="$K1_BUDOWA" $(printf "$K1_BUDOWA/obj/fuzz_%s " $LISTA)
# shellcheck disable=SC2016 # expanded by the inner shell
echo "$LISTA" | tr ' ' '\n' | W="$W" CZAS="$CZAS" B="$K1_BUDOWA" xargs -P "$NARAZ" -I{} sh -c '
    if make -s BUDOWA="$B" fuzz-{} FUZZ_CZAS="$CZAS" FUZZ_OPCJE="-timeout=30 -rss_limit_mb=2048" >"$W/{}.log" 2>&1
    then echo "  [OK]    {}: $(grep -a "^Done" "$W/{}.log" | tail -n 1)"
    else echo {} >>"$W/znalezione.tmp"; echo "  [BŁĄD]  {} (log: $W/{}.log)"; fi'
sort "$W/znalezione.tmp" >"$W/znalezione.txt" 2>/dev/null || : >"$W/znalezione.txt"
rm -f "$W/znalezione.tmp"
info "korpusy skrócone do wejść, które coś wnoszą"
# shellcheck disable=SC2016 # expanded by the inner shell
echo "$LISTA" | tr ' ' '\n' | W="$W" B="$K1_BUDOWA" xargs -P "$NARAZ" -I{} sh -c '
    k=$B/fuzz-korpus-{}; rm -rf "$k.nowy"; mkdir "$k.nowy"
    if "$B/obj/fuzz_{}" -merge=1 "$k.nowy" "$k" >"$W/{}-skrot.log" 2>&1; then rm -rf "$k"; mv "$k.nowy" "$k"; else rm -rf "$k.nowy"; fi'
du -sch "$K1_BUDOWA"/fuzz-korpus-* | tail -n 1
if [ -s "$W/znalezione.txt" ]; then
    echo "[k1] fuzzing: błąd w: $(tr '\n' ' ' <"$W/znalezione.txt")"; exit 1
fi
info "fuzzing: $ILE parserów, żaden się nie zepsuł"
