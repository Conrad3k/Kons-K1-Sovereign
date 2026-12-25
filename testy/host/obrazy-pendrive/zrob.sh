#!/bin/sh
# Obrazy pendrive'ów z exFAT i NTFS do testu test_wolumin (0.30.0, ADR 0116) — zrobione obcymi programami, a nie naszym
# kodem: formatowanie exfatprogs i ntfs-3g, zawartość przez ich sterowniki FUSE (exfat-fuse, ntfs-3g). Obrazy leżą obok,
# skompresowane (exfat.img.xz, ntfs.img.xz): ten skrypt uruchamia się ręcznie, jako root, tylko gdy mają się zmienić.
# Potrzebne pakiety: exfatprogs exfat-fuse ntfs-3g fdisk xz-utils attr.
#   exfat.img  tablica MBR (typ 7, jak karty ze sklepu), etykieta „Łódź 2026”
#   ntfs.img   tablica GPT, etykieta „Kopia zdjęć”; do tego: plik w samym rekordzie, dziurawy (5 GiB), skompresowany,
#              dwie nazwy jednego pliku, dowiązanie
# W obu: polskie i długie nazwy, plik ukryty, pusty, w wielu kawałkach, folder w folderze, folder z 1100 plikami.
# Treść plików: bajt i = (i*31 + 7) mod 251 (test liczy to samo). Użycie: zrob.sh KATALOG_ROBOCZY
set -eu
export LC_ALL=C.UTF-8 TZ=UTC
KAT=$(cd "$(dirname "$0")" && pwd)
R=$1
mkdir -p "$R/m"
wzor() { # wzor PLIK BAJTÓW
    python3 -I -c 'import sys; n=int(sys.argv[2]); d=bytes((i*31+7)%251 for i in range(251)); open(sys.argv[1],"wb").write((d*(n//251+1))[:n])' "$1" "$2"
}
zawartosc() { # wspólna dla obu
    M=$1
    printf 'abc\n' > "$M/Zdjęcie Łódź.txt"
    wzor "$M/duzy.bin" 307200
    : > "$M/pusty.txt"
    mkdir -p "$M/Wakacje/2026 lato" "$M/Duzo" "$M/Dziury"
    wzor "$M/Wakacje/2026 lato/A bardzo długa nazwa pliku ze zdjęciem z wakacji nad morzem, która nie mieści się w jednym wpisie.jpg" 5000
    python3 -I - "$M" <<'PY'
import os, sys
m = sys.argv[1]
wzor = bytes((i * 31 + 7) % 251 for i in range(251)) * 20
for i in range(1100):
    open(f"{m}/Duzo/p{i:04d}.txt", "w").write(str(i))
# the whole volume in files of one cluster, every second of them removed: a big file has to go into the holes
n = 0
try:
    while True:
        with open(f"{m}/Dziury/{n:04d}", "wb") as f:
            f.write(wzor[:4096])
        n += 1
except OSError:
    pass
os.sync()
for i in range(0, n + 1, 2):
    if os.path.exists(f"{m}/Dziury/{i:04d}"):
        os.unlink(f"{m}/Dziury/{i:04d}")
os.sync()
PY
    wzor "$M/kawalki.bin" 3000000
    rm -rf "$M/Dziury"
    printf 'ukryty' > "$M/.ukryty"
}

# exFAT: 24 MiB w partycji MBR od 1 MiB, klaster 4 KiB
rm -f "$R/czesc.img" "$R/exfat.img"
truncate -s 24M "$R/czesc.img"
mkfs.exfat -q -c 4K -L "Łódź 2026" "$R/czesc.img"
L=$(losetup -f --show "$R/czesc.img") # exfat-fuse chce urządzenia, nie pliku
mount.exfat-fuse "$L" "$R/m"
zawartosc "$R/m"
touch -d '2026-07-15 12:30:00' "$R/m/duzy.bin"
umount "$R/m"
sleep 1
losetup -d "$L"
fsck.exfat -n "$R/czesc.img"
truncate -s 26M "$R/exfat.img"
printf 'label: dos\nstart=2048, size=49152, type=7\n' | sfdisk -q "$R/exfat.img" >/dev/null
dd if="$R/czesc.img" of="$R/exfat.img" bs=512 seek=2048 conv=notrunc status=none

# NTFS: 24 MiB w partycji GPT od 1 MiB, klaster 4 KiB
rm -f "$R/czesc.img" "$R/ntfs.img"
truncate -s 24M "$R/czesc.img"
mkntfs -q -F -c 4096 -p 2048 -H 255 -S 63 -L "Kopia zdjęć" "$R/czesc.img"
ntfs-3g -o compression "$R/czesc.img" "$R/m"
zawartosc "$R/m"
printf 'krótki' > "$R/m/w rekordzie.txt"
python3 -I - "$R/m" <<'PY'
import os, sys
m = sys.argv[1]
with open(f"{m}/dziurawy.bin", "wb") as f:
    f.write(b"start")
    f.seek(5 * 1024**3 - 5)
    f.write(b"konec")
os.link(f"{m}/duzy.bin", f"{m}/druga nazwa.bin")
os.symlink("duzy.bin", f"{m}/dowiazanie.bin")
os.mkdir(f"{m}/Skompresowane")
PY
setfattr -h -v 0x00080000 -n system.ntfs_attrib "$R/m/Skompresowane" # nowe pliki w tym folderze: skompresowane
head -c 200000 /dev/zero | tr '\0' 'a' > "$R/m/Skompresowane/skompresowany.bin"
setfattr -h -v 0x02000000 -n system.ntfs_attrib "$R/m/.ukryty"
printf 'x' > "$R/m/ukryty.txt"
setfattr -h -v 0x22000000 -n system.ntfs_attrib "$R/m/ukryty.txt"
touch -d '2026-07-15 12:30:00' "$R/m/duzy.bin"
umount "$R/m"
sleep 1
truncate -s 26M "$R/ntfs.img"
printf 'label: gpt\nstart=2048, size=49152, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7\n' | sfdisk -q "$R/ntfs.img" >/dev/null
dd if="$R/czesc.img" of="$R/ntfs.img" bs=512 seek=2048 conv=notrunc status=none
rm -f "$R/czesc.img"
for o in exfat ntfs; do
    xz -9e -k -c "$R/$o.img" > "$KAT/$o.img.xz"
done
ls -l "$KAT"
