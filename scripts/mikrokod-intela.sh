#!/bin/sh
# Mikrokod procesorów Intela dla jądra K1 (0.31.0, ADR 0119, RYZYKA R79). Pobiera raz pakiet intel-microcode Debiana 13
# (wersja, adres i suma: jadro/wersja.env), sprawdza sumę i wyjmuje z niego pliki z jadro/mikrokod-intela.txt do
# build/pliki-kart/intel-ucode/. Ich nazwy dla CONFIG_EXTRA_FIRMWARE zapisuje w build/mikrokod-intela.lista.
# Zła suma = przerwanie. Plik, którego w nowszym pakiecie nie ma, jest pomijany z ostrzeżeniem (robot idzie dalej).
# Wywołuje go scripts/oprogramowanie-kart.sh.
. "$(dirname "$0")/wspolne.sh"

TABELA=$K1_REPO/jadro/mikrokod-intela.txt
POBRANE=$K1_BUDOWA/pobrane/mikrokod
CEL=$K1_BUDOWA/pliki-kart/intel-ucode
LISTA=$K1_BUDOWA/mikrokod-intela.lista
DEB=$POBRANE/$K1_MIKROKOD_SHA256.deb
mkdir -p "$POBRANE" "$CEL"

pobierz() { curl -fsSL --retry 3 --retry-max-time 60 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 600 -o "$DEB.tmp" "$1"; }
if [ ! -f "$DEB" ]; then
    pobierz "$K1_MIKROKOD_URL/$K1_MIKROKOD_PLIK" || # Debian keeps only the newest versions in its pool
        pobierz "https://snapshot.debian.org/archive/$K1_MIKROKOD_MIGAWKA/$K1_MIKROKOD_PLIK" || blad "nie pobrano mikrokodu Intela"
    mv "$DEB.tmp" "$DEB"
fi
echo "$K1_MIKROKOD_SHA256  $DEB" | sha256sum -c --quiet - || { rm -f "$DEB"; blad "zła suma pakietu intel-microcode"; }

TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
dpkg-deb --fsys-tarfile "$DEB" | tar -x -C "$TMP" --wildcards './usr/lib/firmware/intel-ucode/*'
ZR=$TMP/usr/lib/firmware/intel-ucode
NAZWY= n=0
while read -r plik reszta; do
    case $plik in '' | '#'*) continue ;; esac
    [ -n "$reszta" ] || blad "jadro/mikrokod-intela.txt: wiersz bez opisu: $plik"
    # „.initramfs”: Debian marks the files that may be loaded only at the start — the only time K1 does it
    z=$ZR/$plik; [ -f "$z" ] || z=$z.initramfs
    [ -f "$z" ] || { info "UWAGA: mikrokodu $plik nie ma w intel-microcode $K1_MIKROKOD_WERSJA"; continue; }
    install -m 0644 "$z" "$CEL/$plik"
    touch -d "@$SOURCE_DATE_EPOCH" "$CEL/$plik"
    NAZWY="$NAZWY intel-ucode/$plik" n=$((n + 1))
done <"$TABELA"
[ "$n" -gt 0 ] || blad "pakiet intel-microcode bez plików mikrokodu"
echo "${NAZWY# }" > "$LISTA"
info "mikrokod Intela $K1_MIKROKOD_WERSJA: $n procesorów ($(du -sk "$CEL" | cut -f1) KiB)"
