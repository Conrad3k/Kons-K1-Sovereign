#!/bin/sh
# Obrazy pendrive'ów do testu zapisu (test_zapis, 0.30.0, ADR 0116) — sformatowane obcymi programami:
#   fat32.img  40 MiB, tablica MBR, FAT32 (klaster 512 B), w środku plik JEDEN.TXT
#   fat16.img  16 MiB bez tablicy partycji, FAT16 (klaster 2 KiB)
#   exfat.img  24 MiB bez tablicy partycji, exFAT (klaster 4 KiB)
#   exfat-cudzy.img  obraz z test_wolumin (exfat-fuse): folder „Duzo” z 1100 plikami, który test powiększa
#   fat12.img, ntfs.img  tylko do odczytu: odmowa
# Po teście (drugi argument „sprawdz”): fsck.fat i fsck.exfat bez błędów, mtools czyta plik K1 bajt w bajt i widzi nazwy,
# plik, który był, bez zmian. Użycie: obrazy_zapis.sh KATALOG [sprawdz]
set -eu
OUT=$1
OBRAZY=$(cd "$(dirname "$0")" && pwd)/obrazy-pendrive
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1 PATH="$PATH:/usr/sbin"
wzor() { # PLIK BAJTÓW NR — bajt i = i*7 + i/512 + nr (jak w test_zapis)
    python3 -I -c 'import sys; n=int(sys.argv[2]); k=int(sys.argv[3]); open(sys.argv[1],"wb").write(bytes((i*7+(i>>9)+k)%256 for i in range(n)))' "$1" "$2" "$3"
}
if [ "${2:-}" = sprawdz ]; then
    dd if="$OUT/fat32.img" of="$OUT/czesc.img" bs=512 skip=2048 status=none
    dd if="$OUT/exfat-cudzy.img" of="$OUT/cudzy.img" bs=512 skip=2048 status=none
    for o in czesc.img fat16.img; do
        fsck.fat -n "$OUT/$o" >"$OUT/fsck.txt" 2>&1 || { cat "$OUT/fsck.txt"; echo "fsck.fat: błędy w $o"; exit 1; }
        wzor "$OUT/wzor" 123456 77
        mtype -i "$OUT/$o" "::Z K1.bin" > "$OUT/odczyt"
        cmp -s "$OUT/wzor" "$OUT/odczyt" || { echo "$o: „Z K1.bin” inny niż zapisany"; exit 1; }
        mdir -b -i "$OUT/$o" ::Nazwy > "$OUT/nazwy"
        for n in "ŁÓDŹ.TXT" "łódź (2).txt" "pusty" "morzem (3).jpg"; do
            grep -qF "$n" "$OUT/nazwy" || { cat "$OUT/nazwy"; echo "$o: mtools nie widzi „$n”"; exit 1; }
        done
    done
    mtype -i "$OUT/czesc.img" ::JEDEN.TXT > "$OUT/odczyt" && cmp -s "$OUT/odczyt" "$OUT/jeden" ||
        { echo "fat32: plik, który był, się zmienił"; exit 1; }
    for o in exfat.img cudzy.img; do
        fsck.exfat -n "$OUT/$o" >"$OUT/fsck.txt" 2>&1 && ! grep -qi "error\|corrupt" "$OUT/fsck.txt" ||
            { cat "$OUT/fsck.txt"; echo "fsck.exfat: błędy w $o"; exit 1; }
    done
    echo "obrazy_zapis: fsck.fat i fsck.exfat bez błędów, mtools czyta plik i nazwy K1, plik, który był, nietknięty"
    exit 0
fi
mkdir -p "$OUT"
truncate -s 40M "$OUT/fat32.img"
printf 'label: dos\nstart=2048, type=c\n' | sfdisk -q "$OUT/fat32.img" >/dev/null
truncate -s 39M "$OUT/czesc.img"
mkfs.fat -F 32 -s 1 -n PENDRIVE "$OUT/czesc.img" >/dev/null
wzor "$OUT/jeden" 3000 9
mcopy -i "$OUT/czesc.img" "$OUT/jeden" ::JEDEN.TXT
dd if="$OUT/czesc.img" of="$OUT/fat32.img" bs=512 seek=2048 conv=notrunc status=none
truncate -s 16M "$OUT/fat16.img"
mkfs.fat -F 16 -s 4 "$OUT/fat16.img" >/dev/null
truncate -s 24M "$OUT/exfat.img"
mkfs.exfat -c 4096 -L "Do zapisu" "$OUT/exfat.img" >/dev/null
xz -dc "$OBRAZY/exfat.img.xz" > "$OUT/exfat-cudzy.img"
xz -dc "$OBRAZY/ntfs.img.xz" > "$OUT/ntfs.img"
truncate -s 1440K "$OUT/fat12.img"
mkfs.fat -F 12 "$OUT/fat12.img" >/dev/null
