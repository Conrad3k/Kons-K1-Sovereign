#!/bin/sh
# Składa obrazy sterowników i plików producentów (0.33.0, ADR 0134):
#   build/wynik/sterowniki.img       — podpisane moduły .ko (bez testowych mac80211_hwsim i hci_vhci), indeks.bin (K1M1)
#                                      i firmware/ (karty + regulatory.db), SquashFS-ZSTD + drzewo dm-verity
#   build/wynik/sterowniki.skrot     — linia do /rdzen/jadro/sterowniki.skrot (z polem `za` = suma rozmiarów obrazów stref)
#   build/wynik/sterowniki-test.img  — to samo + moduły testowe (mac80211_hwsim, hci_vhci) dla rdzen-test.squashfs (QEMU)
#   build/wynik/sterowniki-test.skrot — linia do /rdzen/jadro/sterowniki.skrot w rdzen-test.squashfs (za = 0, cały dysk virtio)
# Wymaga: scripts/zbuduj-jadro.sh (build/moduly/, build/pliki-kart-zewn/) i scripts/zbuduj-strefe.sh (rozmiary obrazów stref).
. "$(dirname "$0")/wspolne.sh"

MOD=$K1_BUDOWA/moduly
FW=$K1_BUDOWA/pliki-kart-zewn
[ -d "$MOD" ] && [ -d "$FW" ] || blad "najpierw zbuduj jądro i moduły: scripts/zbuduj-jadro.sh"

ZA=0
for n in $K1_OBRAZY_STREF; do
    plik=$K1_WYNIK/strefa-$n.img
    [ -f "$plik" ] || blad "brak obrazu strefy $plik (scripts/zbuduj-strefe.sh)"
    ZA=$((ZA + $(stat -c %s "$plik")))
done

zbuduj_jeden() { # $1=katalog_roboczy $2=wynik.img $3=wynik.skrot $4=za $5=wyklucz_csv (lub puste)
    kat=$1; img=$2; skrot=$3; za=$4; wykl=$5
    rm -rf "$kat"
    mkdir -p "$kat/moduly" "$kat/firmware"
    for f in "$MOD"/*.ko; do
        [ -f "$f" ] || continue
        b=$(basename "$f" .ko | tr '-' '_')
        case ",$wykl," in
            *,"$b",*) continue ;;
        esac
        install -m 0444 "$f" "$kat/moduly/$(basename "$f")"
    done
    (cd "$FW" && find . -type d | LC_ALL=C sort | while IFS= read -r d; do
        mkdir -p "$kat/firmware/$d"
    done)
    (cd "$FW" && find . -type f | LC_ALL=C sort | while IFS= read -r f; do
        install -m 0444 "$f" "$kat/firmware/$f"
    done)
    if [ -n "$wykl" ]; then
        python3 -I "$K1_REPO/narzedzia/indeks_modulow.py" "$kat" "$kat/indeks.bin" --wyklucz "$wykl"
    else
        python3 -I "$K1_REPO/narzedzia/indeks_modulow.py" "$kat" "$kat/indeks.bin"
    fi
    chmod 0444 "$kat/indeks.bin"
    find "$kat" -type d -exec chmod 0755 {} +
    find "$kat" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
    rm -f "$img" "$img.skrot" "$skrot"
    mksquashfs "$kat" "$img" -quiet -no-progress -noappend -comp zstd -all-root -no-xattrs >/dev/null
    bloki=$(( ($(stat -c %s "$img") + 4095) / 4096 ))
    verity "$img"
    printf '%s %s %s %s\n' "$(cat "$img.skrot")" "$bloki" "$(stat -c %s "$img")" "$za" > "$skrot"
    rm -f "$img.skrot"
    chmod 0444 "$img" "$skrot"
    info "gotowe: $img ($(du -k "$img" | cut -f1) KiB, za=$za)"
}

zbuduj_jeden "$K1_BUDOWA/sterowniki" "$K1_WYNIK/sterowniki.img" "$K1_WYNIK/sterowniki.skrot" "$ZA" "mac80211_hwsim,hci_vhci"
zbuduj_jeden "$K1_BUDOWA/sterowniki-test" "$K1_WYNIK/sterowniki-test.img" "$K1_WYNIK/sterowniki-test.skrot" 0 ""
