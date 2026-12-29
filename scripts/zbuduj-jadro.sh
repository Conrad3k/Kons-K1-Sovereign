#!/bin/sh
# Pobiera (z weryfikacją), konfiguruje i buduje jądro Linux dla K1.
# Wynik: build/wynik/bzImage, build/wynik/jadro.config, build/wynik/strefa-jadro i strefa-jadro.config (jądro
#        strefy, 0.10.0, ADR 0042: te same źródła, fragment jadro/strefa.config), build/naglowki (nagłówki UAPI dla programów K1),
#        build/jadro-obj/usr/gen_init_cpio (narzędzie do budowy initramfs).
# scripts/zbuduj-jadro.sh --naglowki — same nagłówki UAPI (0.25.0: warstwy aplikacji ze Sklepu, scripts/zbuduj-aplikacje.sh;
#        te same sprawdzone źródła, bez budowy jądra).
. "$(dirname "$0")/wspolne.sh"

PLIK=linux-$K1_JADRO_WERSJA.tar.xz
POBRANE=$K1_BUDOWA/pobrane
mkdir -p "$POBRANE" "$K1_WYNIK" "$K1_BUDOWA/zrodla"

# 0.31.0 (ADR 0119): K1's patches of the kernel are in the sources — another set of patches: the sources from the archive again
LATKI_SUMA=$(cat "$K1_REPO"/jadro/latki/*.patch | sha256sum | cut -c1-64)
if [ -d "$K1_JADRO_ZRODLA" ] && [ "$(cat "$K1_JADRO_ZRODLA/.k1-latki-suma" 2>/dev/null)" != "$LATKI_SUMA" ]; then
    info "inne łatki jądra — źródła od nowa"
    rm -rf "$K1_JADRO_ZRODLA"
fi

if [ ! -d "$K1_JADRO_ZRODLA" ]; then
    if [ ! -f "$POBRANE/$PLIK" ]; then
        info "pobieram $PLIK"
        curl -fsSL --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 -o "$POBRANE/$PLIK.tmp" "$K1_JADRO_URL/$PLIK"
        curl -fsSL --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 -o "$POBRANE/linux-$K1_JADRO_WERSJA.tar.sign" "$K1_JADRO_URL/linux-$K1_JADRO_WERSJA.tar.sign"
        mv "$POBRANE/$PLIK.tmp" "$POBRANE/$PLIK"
    fi
    info "sprawdzam sumę SHA-256 (przypiętą w jadro/wersja.env)"
    echo "$K1_JADRO_SHA256  $POBRANE/$PLIK" | sha256sum -c --quiet - || blad "zła suma kontrolna $PLIK"
    if [ -f "$POBRANE/linux-$K1_JADRO_WERSJA.tar.sign" ] && command -v gpg >/dev/null; then
        info "sprawdzam podpis PGP wydania (klucz w jadro/klucze/)"
        GNUPGHOME=$(mktemp -d); export GNUPGHOME
        gpg -q --import "$K1_REPO"/jadro/klucze/*.asc 2>/dev/null
        xz -dc "$POBRANE/$PLIK" | gpg -q --status-fd 1 --verify "$POBRANE/linux-$K1_JADRO_WERSJA.tar.sign" - 2>/dev/null \
            | grep -q '^\[GNUPG:\] VALIDSIG 647F28654894E3BD457199BE38DBBDC86092693E ' || blad "zły podpis PGP"
        rm -rf "$GNUPGHOME"; unset GNUPGHOME
    fi
    info "rozpakowuję źródła"
    tar -C "$K1_BUDOWA/zrodla" -xf "$POBRANE/$PLIK"
    "$K1_REPO/scripts/latki-jadra.sh" naloz "$K1_JADRO_ZRODLA"
    echo "$LATKI_SUMA" > "$K1_JADRO_ZRODLA/.k1-latki-suma"
fi

# 0.25.0: only the UAPI headers (no configuration needed — headers_install is one of the kernel's no-config targets)
if [ "${1:-}" = --naglowki ]; then
    info "same nagłówki UAPI jądra $K1_JADRO_WERSJA"
    mkdir -p "$K1_JADRO_OBJ"
    make_jadra headers_install INSTALL_HDR_PATH="$K1_NAGLOWKI" >/dev/null
    exit 0
fi


# Firmware (ADR 0041, 0119, 0134): CPU microcode stays in the kernel (CONFIG_EXTRA_FIRMWARE); card firmware and
# regulatory.db go into build/pliki-kart-zewn/ for sterowniki.img. Module signing key is derived in build/gen/mod/
# (never inside build/jadro-obj cached by CI), and k1-mod.key is removed right after signing or on exit.
"$K1_REPO/scripts/oprogramowanie-kart.sh"
MOD_KLUCZ=$K1_BUDOWA/gen/mod
trap 'rm -f "$MOD_KLUCZ/k1-mod.key" "$MOD_KLUCZ.nowy/k1-mod.key"; rm -rf "$MOD_KLUCZ.nowy"' EXIT
mkdir -p "$MOD_KLUCZ"
python3 -I "$K1_REPO/narzedzia/klucz_modulow.py" "$MOD_KLUCZ.nowy"
mv -f "$MOD_KLUCZ.nowy/k1-mod.key" "$MOD_KLUCZ/k1-mod.key"
cmp -s "$MOD_KLUCZ.nowy/k1-mod.crt" "$MOD_KLUCZ/k1-mod.crt" 2>/dev/null || mv -f "$MOD_KLUCZ.nowy/k1-mod.crt" "$MOD_KLUCZ/k1-mod.crt"
rm -rf "$MOD_KLUCZ.nowy"

FRAGMENT=$K1_BUDOWA/jadro-fragment.config
{ cat "$K1_REPO/jadro/k1.config" "$K1_BUDOWA/pliki-kart.config"
  printf 'CONFIG_SYSTEM_TRUSTED_KEYS="%s/k1-mod.crt"\n' "$MOD_KLUCZ"; } >"$FRAGMENT"

# Another kernel version in the same build directories: they start from zero. make compares times, and the sources of a
# new version (dates from the tarball) are older than files generated for the old one — 0.10.5 step 7: 7.3.5 over
# 6.18.60 kept 6.18's lib/oid_registry_data.c (not reproducible, a wrong table). The CI cache has the version in its key.
for d in "$K1_JADRO_OBJ" "$K1_STREFA_OBJ"; do
    if [ -d "$d" ] && [ "$(cat "$d/.k1-wersja" 2>/dev/null)" != "$K1_JADRO_WERSJA" ]; then
        info "katalog budowy $(basename "$d") z innej wersji jądra — od zera"
        rm -rf "$d"
    fi
    mkdir -p "$d" && echo "$K1_JADRO_WERSJA" > "$d/.k1-wersja"
done

info "konfiguracja: allnoconfig + jadro/k1.config + mikrokod + klucz modułów"
mkdir -p "$K1_JADRO_OBJ"
make_jadra KCONFIG_ALLCONFIG="$FRAGMENT" allnoconfig >/dev/null
"$K1_REPO/scripts/sprawdz-konfiguracje-jadra.sh" "$FRAGMENT" "$K1_JADRO_OBJ/.config"

# 0.10.0 (ADR 0042): the zone kernel — runs inside a micro machine, started by the VMM strefa; the same sources
info "jądro strefy: allnoconfig + jadro/strefa.config"
mkdir -p "$K1_STREFA_OBJ"
make_jadra_w "$K1_STREFA_OBJ" KCONFIG_ALLCONFIG="$K1_REPO/jadro/strefa.config" allnoconfig >/dev/null
"$K1_REPO/scripts/sprawdz-konfiguracje-jadra.sh" "$K1_REPO/jadro/strefa.config" "$K1_STREFA_OBJ/.config"

# Both kernels. K1's patches never stop a new Linux (the owner's decision, 2026-12-26, ADR 0119): when a kernel does not
# build with them, both are built again without them, and robot.yml opens an Issue.
kompiluj() {
    info "kompilacja jądra i modułów ($K1_CPU wątków)"
    make_jadra -j"$K1_CPU" bzImage modules || return 1
    info "kompilacja jądra strefy ($K1_CPU wątków)"
    make_jadra_w "$K1_STREFA_OBJ" -j"$K1_CPU" bzImage
}
if ! kompiluj; then
    grep -q "$(printf '\tjest\t')" "$K1_JADRO_ZRODLA/.k1-latki" || blad "jądro się nie buduje"
    "$K1_REPO/scripts/latki-jadra.sh" zdejmij "$K1_JADRO_ZRODLA"
    kompiluj
fi
cp "$K1_JADRO_ZRODLA/.k1-latki" "$K1_WYNIK/latki-jadra.txt"
make_jadra headers_install INSTALL_HDR_PATH="$K1_NAGLOWKI" >/dev/null
[ -x "$K1_JADRO_OBJ/usr/gen_init_cpio" ] || make_jadra usr/gen_init_cpio >/dev/null

# Copy and sign modules outside build/jadro-obj (so the CI cache never holds private keys or signed artefacts from a key).
SIGN_FILE=$K1_JADRO_OBJ/scripts/sign-file
[ -x "$SIGN_FILE" ] || blad "brak $SIGN_FILE"
MOD_OUT=$K1_BUDOWA/moduly
rm -rf "$MOD_OUT" "$K1_BUDOWA/modul-bez-podpisu.ko"
mkdir -p "$MOD_OUT"
n_mod=0
while IFS= read -r rel; do
    [ -n "$rel" ] || continue
    case "$rel" in
        *.o) rel=${rel%.o}.ko ;;
    esac
    zr=$K1_JADRO_OBJ/$rel
    [ -f "$zr" ] || blad "brak zbudowanego modułu: $zr"
    b=$(basename "$rel")
    [ "${b%.ko}" != "$b" ] || blad "nieoczekiwany wpis w modules.order: $rel"
    cel=$MOD_OUT/$b
    [ ! -e "$cel" ] || blad "powtórzona nazwa modułu: $b"
    if [ "$b" = "hci_vhci.ko" ] && [ ! -f "$K1_BUDOWA/modul-bez-podpisu.ko" ]; then
        install -m 0444 "$zr" "$K1_BUDOWA/modul-bez-podpisu.ko"
        touch -d "@$SOURCE_DATE_EPOCH" "$K1_BUDOWA/modul-bez-podpisu.ko"
    fi
    "$SIGN_FILE" sha512 "$MOD_KLUCZ/k1-mod.key" "$MOD_KLUCZ/k1-mod.crt" "$zr" "$cel"
    chmod 0444 "$cel"
    touch -d "@$SOURCE_DATE_EPOCH" "$cel"
    n_mod=$((n_mod + 1))
done < "$K1_JADRO_OBJ/modules.order"
rm -f "$MOD_KLUCZ/k1-mod.key"
[ "$n_mod" -gt 0 ] || blad "brak modułów w modules.order"
[ -f "$K1_BUDOWA/modul-bez-podpisu.ko" ] || blad "brak próbki niepodpisanego modułu (hci_vhci.ko)"
info "podpisano $n_mod modułów jądra (SHA-512, $(du -sk "$MOD_OUT" | cut -f1) KiB)"

cp "$K1_JADRO_OBJ/arch/x86/boot/bzImage" "$K1_WYNIK/bzImage"
cp "$K1_JADRO_OBJ/.config" "$K1_WYNIK/jadro.config"
info "gotowe: $K1_WYNIK/bzImage ($(du -k "$K1_WYNIK/bzImage" | cut -f1) KiB)"
cp "$K1_STREFA_OBJ/arch/x86/boot/bzImage" "$K1_WYNIK/strefa-jadro"
cp "$K1_STREFA_OBJ/.config" "$K1_WYNIK/strefa-jadro.config"
info "gotowe: $K1_WYNIK/strefa-jadro ($(du -k "$K1_WYNIK/strefa-jadro" | cut -f1) KiB)"
