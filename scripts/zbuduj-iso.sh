#!/bin/sh
# Składa obraz ISO K1 (ADR 0010, 0136): do maszyny wirtualnej, na płytę albo na pendrive — uruchamia K1 i go instaluje.
#   build/wynik/k1-<wersja>.iso (z --test: k1-<wersja>-test.iso z k1-test.efi — tylko do testów) — UEFI: shim + GRUB podpisane (Ubuntu); BIOS: GRUB El Torito → k1.efi.
# Od 0.33.6 (ADR 0136) na płycie jest ten sam system co na pendrivie: miejsce A z obrazu USB jako /k1/a.img (GRUB uruchamia
# z niego k1.efi jak z pendrive'a; za nim sterowniki i obrazy stref), a reszta partycji K1-EFI bez zer jako /k1/reszta.img.
# Gdzie co leży, mówi opis płyty (src/wspolne/k1_plyta.h) — nadzorca składa z tego partycję K1-EFI (src/nadzorca/plyta.c).
# Powtarzalne: te same wejścia = ten sam plik. Wymaga: scripts/zbuduj-usb.sh (ten sam wariant, z --test albo bez).
. "$(dirname "$0")/wspolne.sh"

# 0.13.0 step 4 (ADR 0059): --test — the same disc with k1-test.efi (the log on the serial port) for the tests in QEMU,
# k1-<version>-test.iso; never released
ISO=$K1_BUDOWA/iso USB=$K1_BUDOWA/usb WYJSCIE=$K1_WYNIK/k1-$K1_WERSJA.iso TEST=
if [ "${1:-}" = --test ]; then ISO=$K1_BUDOWA/iso-test USB=$K1_BUDOWA/usb-test WYJSCIE=$K1_WYNIK/k1-$K1_WERSJA-test.iso TEST=1; fi
PODPISZ=$K1_BUDOWA/obj/podpisz
[ -f "$USB/esp.img" ] && [ -x "$PODPISZ" ] || blad "najpierw zbuduj obraz USB: scripts/zbuduj-usb.sh${TEST:+ --test}"
for n in grub-mkimage xorriso mformat mcopy apt-get dpkg-deb python3; do command -v $n >/dev/null || blad "brak $n (scripts/przygotuj-srodowisko.sh)"; done

polozenie_w_iso() { # $1 = a file on the disc → its first byte in the ISO (a file lies there in one piece)
    lba=$(xorriso -indev "$WYJSCIE" -find "$1" -exec report_lba 2>/dev/null | sed -n 's/^File data lba: *[0-9]* *, *\([0-9]*\) *,.*/\1/p')
    case $lba in *[!0-9]*|'') blad "$1: nie wiadomo, gdzie leży w ISO (albo w kilku kawałkach)" ;; esac
    echo $((lba * 2048))
}

info "obraz ISO $WYJSCIE"
rm -rf "$ISO"; mkdir -p "$ISO/k1" "$ISO/boot/grub/i386-pc" "$ISO/.disk"
# The parts of the stick's K1-EFI that are not zeros: slot A for GRUB, the rest beside it (the list: od, dl, file, where in it)
python3 -I "$K1_REPO/scripts/plyta.py" podziel "$USB/esp.img" "$ISO/k1" "$USB/czesci-plyty.txt" || blad "podział K1-EFI na części"
{ grub_poczatek; cat <<CFG; } > "$ISO/boot/grub/grub.cfg"
$(! klucz_do_wpisania "$TEST" || grub_klucz)
k1_obraz_startowy
echo ""
menuentry "Kons K1 $K1_WERSJA" {
    loopback k1sys /k1/a.img
    linux (k1sys)/k1.efi
}
CFG
printf 'Kons K1 %s\n' "$K1_WERSJA" > "$ISO/.disk/info"
obrazy_startowe | while IFS=: read -r zrodlo cel; do mkdir -p "$ISO$(dirname "$cel")" && cp "$zrodlo" "$ISO$cel"; done

# UEFI: shim + GRUB signed by Microsoft / Canonical (efi_podpisane, wspolne.sh) in a FAT image, with K1's key for
# MokManager; GRUB takes MokManager and the card with the steps from the disc (ADR 0108).
efi_podpisane
if klucz_do_wpisania "$TEST"; then
    klucz_cfg > "$K1_BUDOWA/klucz.cfg"
    for para in $(pliki_klucza "$K1_BUDOWA") "$K1_EFI/mmx64.efi:/EFI/BOOT/mmx64.efi"; do
        mkdir -p "$ISO$(dirname "${para#*:}")" && cp "${para%%:*}" "$ISO${para#*:}"
    done
fi
K1_FAT_PIERWSZY="$K1_WYNIK/k1-sb.cer:/K1.cer" obraz_fat "$ISO/efi.img" 8 4b314953 "$K1_EFI/shimx64.efi.signed.latest:/EFI/BOOT/BOOTX64.EFI" \
    "$K1_EFI/gcdx64.efi.signed:/EFI/BOOT/grubx64.efi"
# BIOS: GRUB's El Torito image (not a PE file, nothing to sign) with the modules built in; it finds
# the disc by /.disk/info like the UEFI one.
cat > "$K1_BUDOWA/iso-bios.cfg" <<'CFG'
search --no-floppy --file --set=root /.disk/info
set prefix=($root)/boot/grub
configfile $prefix/grub.cfg
CFG
grub-mkimage -O i386-pc-eltorito -o "$ISO/boot/grub/i386-pc/eltorito.img" -c "$K1_BUDOWA/iso-bios.cfg" -p /boot/grub \
    biosdisk iso9660 loopback fat part_msdos part_gpt search search_fs_file configfile normal linux echo test all_video gfxterm vbe \
    video_bochs png gfxterm_background smbios regexp >"$K1_BUDOWA/iso.log" 2>&1 || { cat "$K1_BUDOWA/iso.log"; blad "grub-mkimage (BIOS)"; }

find "$ISO" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
rm -f "$WYJSCIE"
# Hybrid image (CD and USB stick, BIOS and UEFI) like grub-mkrescue, but with the signed EFI files and
# fixed dates/GUIDs: the same inputs give the same ISO.
DATA=$(date -u -d "@$SOURCE_DATE_EPOCH" +%Y%m%d%H%M%S00)
xorriso -as mkisofs -graft-points --modification-date="$DATA" -V K1 \
    -b boot/grub/i386-pc/eltorito.img -no-emul-boot -boot-load-size 4 -boot-info-table --grub2-boot-info \
    --grub2-mbr /usr/lib/grub/i386-pc/boot_hybrid.img --efi-boot efi.img -efi-boot-part --efi-boot-image \
    --protective-msdos-label -o "$WYJSCIE" -r --sort-weight 0 / --sort-weight 1 /boot "$ISO" \
    -- -volume_date all_file_dates "=$SOURCE_DATE_EPOCH" -volume_date uuid "$DATA" \
    -boot_image any gpt_disk_guid=volume_date_uuid >>"$K1_BUDOWA/iso.log" 2>&1 || { cat "$K1_BUDOWA/iso.log"; blad "xorriso"; }
# The block that says where the parts lie, then the check: the K1-EFI put together from the ISO is the stick's
# shellcheck disable=SC2046 # one "od:poz:dl" per word
"$PODPISZ" plyta "$WYJSCIE" "$(stat -c %s "$USB/esp.img")" $(python3 -I "$K1_REPO/scripts/plyta.py" polozenie "$USB/czesci-plyty.txt" \
    "$(polozenie_w_iso /k1/a.img)" "$(polozenie_w_iso /k1/reszta.img)") || blad "opis płyty (podpisz plyta)"
python3 -I "$K1_REPO/scripts/plyta.py" sprawdz "$WYJSCIE" "$USB/esp.img" || blad "K1-EFI z płyty nie jest ta sama co na pendrivie"
[ -n "$TEST" ] || (cd "$K1_WYNIK" && sha256sum "k1-$K1_WERSJA.iso" > "k1-$K1_WERSJA.iso.sha256")
info "gotowe: $WYJSCIE ($(du -k "$WYJSCIE" | cut -f1) KiB)"
