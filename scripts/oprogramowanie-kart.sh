#!/bin/sh
# Pliki od producentów kart, baza przepisów radiowych i mikrokod procesorów dla jądra K1 (ADR 0041, 0119, 0134).
# Czyta jadro/oprogramowanie-kart.txt (nazwa, ścieżka w linux-firmware, SHA-256), pobiera każdy plik raz do
# build/pobrane/pliki-kart/<wersja>/ i sprawdza sumę. Zła suma = przerwanie.
# Od ADR 0134 w jądrze (CONFIG_EXTRA_FIRMWARE, build/pliki-kart/) zostaje wyłącznie mikrokod procesorów (amd-ucode/* i
# intel-ucode/*, wczytywany przed montowaniem dysku); reszta plików producentów oraz podpisana baza regulatory.db trafia do
# build/pliki-kart-zewn/ i stamtąd do katalogu firmware/ obrazu sterowniki.img.
# Wywołuje go scripts/zbuduj-jadro.sh.
. "$(dirname "$0")/wspolne.sh"

TABELE="$K1_REPO/jadro/oprogramowanie-kart.txt $K1_REPO/jadro/pliki-wzmacniaczy.txt"
TABELA=$(mktemp) # both in one
trap 'rm -f "$TABELA"' EXIT
cat $TABELE >"$TABELA"
NARAZ=40 # more missing files than this: the whole release at once — the servers refuse a downloader that asks for each
POBRANE=$K1_BUDOWA/pobrane/pliki-kart/$K1_PLIKI_KART_WERSJA
KATALOG=$K1_BUDOWA/pliki-kart
ZEWN=$K1_BUDOWA/pliki-kart-zewn
FRAGMENT=$K1_BUDOWA/pliki-kart.config
mkdir -p "$POBRANE"
rm -rf "$KATALOG" "$ZEWN"
mkdir -p "$KATALOG" "$ZEWN"

# The last source (0.26.0): the whole release of linux-firmware (a few hundred MB) from kernel.org's file server, which
# answers when git.kernel.org and gitlab.com refuse a downloader; only the files of the table are taken out of it.
z_wydania() {
    info "pliki kart z całego wydania linux-firmware (cdn.kernel.org) — kilkaset MB, raz"
    TMP=$(mktemp -d)
    awk -v w="linux-firmware-$K1_PLIKI_KART_WERSJA" '$1 !~ /^#/ && NF == 3 { print w "/" $2 }' "$TABELA" | sort -u >"$TMP/lista" # tar takes a path asked for twice as missing
    curl -fsSL --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 1800 \
        "$K1_PLIKI_KART_WYDANIE/linux-firmware-$K1_PLIKI_KART_WERSJA.tar.xz" |
        tar -xJ -C "$TMP" --strip-components=1 -T "$TMP/lista" || { rm -rf "$TMP"; blad "nie pobrano plików kart"; }
    while read -r z_nazwa z_sciezka _; do
        case $z_nazwa in '' | '#'*) continue ;; esac
        [ -f "$POBRANE/$z_nazwa" ] && continue
        mkdir -p "$(dirname "$POBRANE/$z_nazwa")"
        cp "$TMP/$z_sciezka" "$POBRANE/$z_nazwa"
    done <"$TABELA"
    rm -rf "$TMP"
}

# One file: downloaded once, checked every time. When kernel.org fails once, the rest come from the mirror straight
# away: run 108 (PR Kons-OS#123) spent over 40 minutes trying an unreachable git.kernel.org four times for each of 33 files.
# --retry-max-time: a server that is asked too often (429) may name an hour to wait, and curl would wait it.
GLOWNE_PADLO=
pobierz() { # <name> <path in linux-firmware> <sha256> <dest_dir>
    cel=$POBRANE/$1
    if [ ! -f "$cel" ]; then
        mkdir -p "$(dirname "$cel")"
        if [ -n "$GLOWNE_PADLO" ] ||
            ! curl -fsSL --retry 3 --retry-max-time 60 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 300 -o "$cel.tmp" "$K1_PLIKI_KART_URL/$2?h=$K1_PLIKI_KART_WERSJA"; then
            [ -n "$GLOWNE_PADLO" ] || info "git.kernel.org nie odpowiada — pliki kart z zapasu (gitlab.com)"
            GLOWNE_PADLO=1
            curl -fsSL --retry 3 --retry-max-time 60 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 300 -o "$cel.tmp" "$K1_PLIKI_KART_ZAPAS/$K1_PLIKI_KART_WERSJA/$2" || z_wydania
        fi
        [ -f "$cel" ] || mv "$cel.tmp" "$cel"
        rm -f "$cel.tmp"
    fi
    echo "$3  $cel" | sha256sum -c --quiet - || { rm -f "$cel"; blad "zła suma kontrolna $1"; }
    mkdir -p "$(dirname "$4/$1")"
    install -m 0444 "$cel" "$4/$1"
    touch -d "@$SOURCE_DATE_EPOCH" "$4/$1"
}

brakuje=$(awk '$1 !~ /^#/ && NF == 3 { print $1 }' "$TABELA" | while read -r f; do [ -f "$POBRANE/$f" ] || echo "$f"; done | wc -l)
[ "$brakuje" -le "$NARAZ" ] || z_wydania

NAZWY=
n_wbud=0
n_zewn=0
while read -r nazwa sciezka suma reszta; do
    case $nazwa in '' | '#'*) continue ;; esac
    [ -n "$suma" ] && [ -z "$reszta" ] || blad "jadro/oprogramowanie-kart.txt, jadro/pliki-wzmacniaczy.txt: zły wiersz „$nazwa”"
    case $nazwa in
        amd-ucode/*)
            pobierz "$nazwa" "$sciezka" "$suma" "$KATALOG"
            NAZWY="$NAZWY $nazwa"
            n_wbud=$((n_wbud + 1)) ;;
        *)
            pobierz "$nazwa" "$sciezka" "$suma" "$ZEWN"
            n_zewn=$((n_zewn + 1)) ;;
    esac
done <"$TABELA"

ARCH=wireless-regdb-$K1_REGDB_WERSJA.tar.xz
if [ ! -f "$POBRANE/$ARCH" ]; then
    curl -fsSL --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 300 -o "$POBRANE/$ARCH.tmp" "$K1_REGDB_URL/$ARCH" || blad "nie pobrano $ARCH"
    mv "$POBRANE/$ARCH.tmp" "$POBRANE/$ARCH"
fi
echo "$K1_REGDB_SHA256  $POBRANE/$ARCH" | sha256sum -c --quiet - || { rm -f "$POBRANE/$ARCH"; blad "zła suma $ARCH"; }
tar -C "$ZEWN" -xJf "$POBRANE/$ARCH" --strip-components=1 \
    "wireless-regdb-$K1_REGDB_WERSJA/regulatory.db" "wireless-regdb-$K1_REGDB_WERSJA/regulatory.db.p7s"
chmod 0444 "$ZEWN/regulatory.db" "$ZEWN/regulatory.db.p7s"
touch -d "@$SOURCE_DATE_EPOCH" "$ZEWN/regulatory.db" "$ZEWN/regulatory.db.p7s"

# 0.31.0 (ADR 0119): Intel's microcode — stays built into the kernel (loaded before mounting disks)
"$K1_REPO/scripts/mikrokod-intela.sh"
NAZWY="${NAZWY# } $(cat "$K1_BUDOWA/mikrokod-intela.lista")"
NAZWY="${NAZWY# }"

printf 'CONFIG_EXTRA_FIRMWARE="%s"\nCONFIG_EXTRA_FIRMWARE_DIR="%s"\n' "$NAZWY" "$KATALOG" >"$FRAGMENT"
info "mikrokod w jądrze: $n_wbud AMD + Intel ($(du -sk "$KATALOG" | cut -f1) KiB); pliki kart w sterowniki.img: $n_zewn + wireless-regdb $K1_REGDB_WERSJA ($(du -sk "$ZEWN" | cut -f1) KiB)"
