#!/bin/sh
# Buduje same warstwy aplikacji ze Sklepu (0.25.0, ADR 0094) — bez jądra, rdzenia i obrazów startowych. Używa go workflow
# .github/workflows/sklep.yml (wydanie k1-sklep: aplikacje mają własne wersje, niezależne od wydań K1), człowiek może też.
# Warstwę składa ten sam scripts/zbuduj-strefe.sh co budowa K1, razem z obrazem bazowym (warstwa leży na nim i nie może
# mieć jego plików), więc potrzebuje tego samego: nagłówków UAPI jądra (scripts/zbuduj-jadro.sh --naglowki), musl,
# programów strefy, Mesy, FFmpeg i sterownika VA strefy.
# Wynik: build/wynik/k1-sklep-<obraz>.img i .img.linia każdej aplikacji (scripts/aplikacje-sklepu.py; z osobną wersją
# angielską też k1-sklep-<obraz>-en.img — ADR 0103) oraz
# build/wynik/strefa-baza.zgodnosc (ADR 0073: dla jakiego obrazu bazowego są te warstwy).
. "$(dirname "$0")/wspolne.sh"

[ -d "$K1_NAGLOWKI/include/linux" ] || "$K1_REPO/scripts/zbuduj-jadro.sh" --naglowki
"$K1_REPO/scripts/zbuduj-musl.sh"
info "programy strefy (musl, statycznie)"
make -s -C "$K1_REPO" BUDOWA="$K1_BUDOWA" NAGLOWKI="$K1_NAGLOWKI/include" \
    "$K1_BUDOWA/bin/gosc" "$K1_BUDOWA/bin/kompozytor" "$K1_BUDOWA/bin/przekaznik" "$K1_BUDOWA/bin/agent" \
    "$K1_BUDOWA/strefa-va/virtio_gpu_drv_video.so"
"$K1_REPO/scripts/zbuduj-mese.sh"
"$K1_REPO/scripts/zbuduj-ffmpeg.sh"
"$K1_REPO/scripts/zbuduj-strefe.sh"
python3 -I "$K1_REPO/scripts/zgodnosc-bazy.py" > "$K1_WYNIK/strefa-baza.zgodnosc" || blad "zgodność obrazu bazowego"
for o in $(python3 -I "$K1_REPO/scripts/aplikacje-sklepu.py" --warstwy); do
    [ -s "$K1_WYNIK/k1-sklep-$o.img.linia" ] || blad "brak warstwy aplikacji $o"
done
info "gotowe: warstwy aplikacji ze Sklepu dla obrazu bazowego $(cut -c1-16 "$K1_WYNIK/strefa-baza.zgodnosc")…"
