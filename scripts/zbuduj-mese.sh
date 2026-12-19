#!/bin/sh
# Mesa dla strefy przeglądarki — szybka grafika (0.10.9 krok 6, ADR 0049 pkt 7, plan S36, S43): przeglądarka w sesji
# z szybką grafiką rysuje kartą przez Mesę z opcją intel-virtio-experimental (sterownik iris, karty Intela od Gen8)
# albo amdgpu-virtio (sterownik radeonsi, karty AMD — od 0.14.8 krok 5, ADR 0079) — jej prośby idą mostem native
# context do pośrednika grafiki K1 (src/posrednik), który sprawdza każdą.
# Trzy etapy (Mesa 26 kompiluje swoje małe programy karty Intela z OpenCL C — a to wymaga LLVM):
#   1. narzędzia na komputer budowy: mesa_clc i vtn_bindgen2 (z LLVM 18 Ubuntu, libclc, tłumaczem SPIR-V) —
#      tylko do budowy, nie trafiają do strefy;
#   2. libdrm_amdgpu 2.4.134 statycznie (radeonsi wymaga co najmniej 2.4.133; Debian 13 i Ubuntu 24.04 mają starszą) —
#      tylko ona, z jej nagłówkiem amdgpu.h; rdzeń libdrm zostaje z systemu (w strefie libdrm2 z tabeli strefy: z niej
#      libdrm_amdgpu woła tylko funkcje, które ma od dawna — drmIoctl, drmSyncobj…, drmPrime…);
#   3. Mesa dla strefy: tylko iris (+ intel-virtio) i radeonsi (+ amdgpu-virtio), EGL (Wayland, bez GLX), GBM, OpenGL
#      i GLES 2, bez LLVM, VA-API, Vulkan i narzędzi. Linkowana z bibliotekami komputera budowy (Ubuntu 24.04, glibc
#      2.39), w strefie działa z bibliotekami Debiana 13 (glibc 2.41 i nowszy libstdc++ — zgodne wstecz; libdrm2
#      i libelf1t64 — radeonsi czyta nią swoje shadery — z tabeli strefy).
# Źródła i sumy: src/zewnetrzne/mesa/zrodla.txt. Wynik: build/mesa/inst/usr/lib/x86_64-linux-gnu/ (okrojone),
# scripts/zbuduj-strefe.sh kopiuje je do obrazu strefy. Pomija budowę, gdy build/mesa/gotowe ma ten sam znak (skrót
# tabeli, tego skryptu i łatek w src/zewnetrzne/mesa/latki/) — CI na PR-ze przywraca build/mesa z pamięci podręcznej
# (.github/workflows/k1.yml).
# Kod obcy: jego własne flagi i ostrzeżenia (jak Wuffs, libva); powtarzalnie: SOURCE_DATE_EPOCH, build-id z treści.
. "$(dirname "$0")/wspolne.sh"

B=$K1_BUDOWA/mesa
POB=$K1_BUDOWA/pobrane/mesa
TABELA=$K1_REPO/src/zewnetrzne/mesa/zrodla.txt
LATKI=$K1_REPO/src/zewnetrzne/mesa/latki
ZNAK=$(cat "$TABELA" "$0" "$LATKI"/*.patch | sha256sum | cut -d' ' -f1)
if [ -f "$B/gotowe" ] && [ "$(cat "$B/gotowe")" = "$ZNAK" ]; then
    info "mesa: gotowa (bez zmian w tabeli i skrypcie)"
    exit 0
fi
rm -rf "$B"
mkdir -p "$B/zr" "$B/meson-py" "$POB"

# A row's first column may hold several addresses of the same file, separated by "|" (0.24.0, #85: a mirror goes away —
# the next one); the file keeps the name of the first, so the cache of build/pobrane stays valid.
while read -r adresy suma reszta; do
    case $adresy in '' | '#'*) continue ;; esac
    [ -n "$suma" ] && [ -z "$reszta" ] || blad "src/zewnetrzne/mesa/zrodla.txt: zły wiersz „$adresy”"
    adres=${adresy%%|*}
    plik=$POB/$(basename "$adres")
    if [ ! -f "$plik" ]; then
        reszta_adresow=$adresy
        while [ -n "$reszta_adresow" ]; do
            adres=${reszta_adresow%%|*}
            [ "$adres" = "$reszta_adresow" ] && reszta_adresow= || reszta_adresow=${reszta_adresow#*|}
            if curl -fsSL --retry 3 --connect-timeout 30 --speed-limit 2048 --speed-time 60 --max-time 900 \
                -o "$plik.tmp" "$adres"; then
                mv "$plik.tmp" "$plik"
                break
            fi
            info "mesa: nie pobrano z $adres — następny adres"
        done
        [ -f "$plik" ] || blad "nie pobrano $(basename "$plik") z żadnego adresu"
    fi
    echo "$suma  $plik" | sha256sum -c --quiet - || { rm -f "$plik"; blad "zła suma kontrolna $(basename "$plik")"; }
    case $plik in
        *.whl) python3 -I -m zipfile -e "$plik" "$B/meson-py" ;;
        *) tar xf "$plik" -C "$B/zr" ;;
    esac
done <"$TABELA"

ZR=$(find "$B/zr" -mindepth 1 -maxdepth 1 -type d -name 'mesa-*')
[ -d "$ZR" ] || blad "brak źródeł Mesy"
# our patches of Mesa (0.16.5): each a small fix of the bridge, described in its own header and in docs/ZALEZNOSCI.md
for latka in "$LATKI"/*.patch; do
    patch -p1 -s -N -d "$ZR" <"$latka" || blad "łatka $(basename "$latka") nie pasuje do Mesy"
done
DRM=$(find "$B/zr" -mindepth 1 -maxdepth 1 -type d -name 'libdrm-*')
[ -d "$DRM" ] || blad "brak źródeł libdrm"
# meson from the wheel, run by the system's Python 3 (python3-mako, -packaging, -yaml from apt); ninja from apt
PY=/usr/bin/python3
meson() { PYTHONPATH="$B/meson-py" "$PY" -m mesonbuild.mesonmain "$@"; }
export PYTHONPATH="$B/meson-py" PATH="/usr/bin:$PATH"
LLVM=/usr/lib/llvm-18/bin
[ -x "$LLVM/llvm-config" ] || blad "brak LLVM 18 (scripts/przygotuj-srodowisko.sh)"

info "mesa: etap 1 — narzędzia budowy (mesa_clc, vtn_bindgen2, z LLVM 18)"
(cd "$ZR" && PATH="$LLVM:$PATH" meson setup "$B/narzedzia" -Dbuildtype=release -Dplatforms= -Dgallium-drivers= \
    -Dvulkan-drivers= -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dopengl=false -Dgles1=disabled -Dgles2=disabled \
    -Dllvm=enabled -Dshared-llvm=enabled -Dmesa-clc=enabled -Dinstall-mesa-clc=true -Dvalgrind=disabled \
    -Dlibunwind=disabled -Dzstd=disabled -Dxmlconfig=disabled -Dexpat=disabled) >"$B/narzedzia.log" 2>&1 ||
    { tail -20 "$B/narzedzia.log"; blad "mesa: konfiguracja narzędzi nieudana"; }
ninja -C "$B/narzedzia" src/compiler/clc/mesa_clc src/compiler/spirv/vtn_bindgen2 >>"$B/narzedzia.log" 2>&1 ||
    { tail -20 "$B/narzedzia.log"; blad "mesa: narzędzia się nie budują"; }
cat >"$B/narzedzia.ini" <<EOF
[binaries]
mesa_clc = '$B/narzedzia/src/compiler/clc/mesa_clc'
vtn_bindgen2 = '$B/narzedzia/src/compiler/spirv/vtn_bindgen2'
EOF

info "mesa: etap 2 — libdrm_amdgpu (statycznie, dla radeonsi)"
(cd "$DRM" && meson setup "$B/drm" --prefix=/usr --libdir=lib -Dbuildtype=release -Ddefault_library=static \
    -Damdgpu=enabled -Dintel=disabled -Dradeon=disabled -Dnouveau=disabled -Dvmwgfx=disabled -Domap=disabled \
    -Dexynos=disabled -Dfreedreno=disabled -Dtegra=disabled -Dvc4=disabled -Detnaviv=disabled -Dcairo-tests=disabled \
    -Dman-pages=disabled -Dvalgrind=disabled -Dtests=false -Dudev=false -Dc_args="-ffile-prefix-map=$DRM=.") \
    >"$B/drm.log" 2>&1 || { tail -20 "$B/drm.log"; blad "mesa: konfiguracja libdrm nieudana"; }
ninja -C "$B/drm" amdgpu/libdrm_amdgpu.a >>"$B/drm.log" 2>&1 || { tail -20 "$B/drm.log"; blad "mesa: libdrm się nie buduje"; }
# only libdrm_amdgpu: its library, its header and a pkg-config file that takes libdrm itself from the system
WERSJA_DRM=$(basename "$DRM" | cut -d- -f2)
mkdir -p "$B/drm-pc" "$B/drm-inc/libdrm" "$B/drm-lib"
cp "$B/drm/amdgpu/libdrm_amdgpu.a" "$B/drm-lib/"
# 0.24.0: libdrm's own handle table (handle_table.c, hidden in its shared library) has a function named like one of
# Mesa's (util/u_handle_table.c: handle_table_remove) — linked statically into libgallium together with the VA frontend,
# the two clash; libdrm's four get our prefix
for s in insert remove lookup fini; do echo "handle_table_$s k1drm_handle_table_$s"; done >"$B/drm-nazwy.txt"
objcopy --redefine-syms="$B/drm-nazwy.txt" "$B/drm-lib/libdrm_amdgpu.a" || blad "mesa: zmiana nazw w libdrm_amdgpu nieudana"
cp "$DRM/amdgpu/amdgpu.h" "$B/drm-inc/libdrm/"
printf '%s\n' "Name: libdrm_amdgpu" "Description: libdrm_amdgpu, static (K1)" "Version: $WERSJA_DRM" "Requires: libdrm" \
    "Libs: -L$B/drm-lib -ldrm_amdgpu -pthread" "Cflags: -I$B/drm-inc/libdrm -pthread" >"$B/drm-pc/libdrm_amdgpu.pc"
# Mesa asks every libdrm module for the highest version any driver needs (radeonsi: libdrm_amdgpu's) — libdrm itself
# only by policy: its functions are the same since 2.4.124 (core-symbols.txt). So libdrm itself under our version
# number, its header and library from the system; scripts/zbuduj-strefe.sh checks Mesa calls nothing the zone's lacks.
printf '%s\n' "Name: libdrm" "Description: libdrm from the system, version of libdrm_amdgpu (K1)" "Version: $WERSJA_DRM" \
    "Libs: $(pkg-config --libs libdrm)" "Cflags: $(pkg-config --cflags libdrm)" >"$B/drm-pc/libdrm.pc"
export PKG_CONFIG_PATH="$B/drm-pc"

info "mesa: etap 3 — Mesa dla strefy (iris + intel-virtio, radeonsi + amdgpu-virtio, EGL na Waylandzie, GBM, VA-API radeonsi, bez LLVM)"
(cd "$ZR" && meson setup "$B/strefa" --native-file "$B/narzedzia.ini" --prefix=/usr --libdir=lib/x86_64-linux-gnu \
    -Dbuildtype=release -Db_ndebug=true -Dplatforms=wayland -Dgallium-drivers=iris,radeonsi -Dvulkan-drivers= \
    -Dintel-virtio-experimental=true -Damdgpu-virtio=true -Dmesa-clc=system -Dprecomp-compiler=system -Dllvm=disabled \
    -Dglx=disabled \
    -Dglvnd=disabled -Degl=enabled -Dgbm=enabled -Dopengl=true -Dgles1=disabled -Dgles2=enabled -Dgallium-va=enabled \
    -Dvideo-codecs=h264dec,h265dec,vp9dec,av1dec -Dxmlconfig=disabled -Dvalgrind=disabled -Dlibunwind=disabled -Dzstd=disabled -Dintel-rt=disabled \
    -Dtools= -Dbuild-tests=false -Dshader-cache=enabled -Dgallium-extra-hud=false -Dlmsensors=disabled \
    -Dperfetto=false -Dc_args="-ffile-prefix-map=$ZR=." -Dcpp_args="-ffile-prefix-map=$ZR=.") >"$B/strefa.log" 2>&1 ||
    { tail -20 "$B/strefa.log"; blad "mesa: konfiguracja nieudana"; }
ninja -C "$B/strefa" >>"$B/strefa.log" 2>&1 || { tail -20 "$B/strefa.log"; blad "mesa: budowa nieudana"; }
DESTDIR="$B/inst" ninja -C "$B/strefa" install >>"$B/strefa.log" 2>&1 || blad "mesa: instalacja nieudana"
L=$B/inst/usr/lib/x86_64-linux-gnu
rm -rf "$B/inst/usr/include" "$L/pkgconfig" "$B/inst/usr/share"
find "$L" -maxdepth 1 -type l -name '*.so' -delete # the links for linking (libEGL.so…); libgallium-*.so stays
find "$L" -name '*.so*' -type f -exec strip --strip-unneeded {} +
# 0.24.0 (#68, ADR 0093): the VA driver of radeonsi — films by an AMD card decoded by its VCN through the same bridge
for f in libEGL.so.1 libGLESv2.so.2 libgbm.so.1 gbm/dri_gbm.so dri/radeonsi_drv_video.so; do [ -e "$L/$f" ] || blad "mesa: brak $f"; done
ls "$L"/libgallium-*.so >/dev/null 2>&1 || blad "mesa: brak libgallium"
echo "$ZNAK" >"$B/gotowe"
info "mesa: gotowa — $(du -sk "$L" | cut -f1) KiB (bibliotek: $(find "$L" -name '*.so*' -type f | wc -l))"
