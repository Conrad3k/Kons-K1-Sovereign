#!/bin/sh
# Test 0.21.0 (powtarzalny; ADR 0089): SKALA INTERFEJSU — okna K1 w 150 %, 125 % i 75 % na ekranie QEMU. Obraz testowy
# z opisem ekranu; dysk-znak „k1-test-opis-s<procent>” każe programowi testowemu poprosić ekran o skalę, gdy na ekranie
# jest okno Kalkulatora (tak, jak poprosi Ustawienia → Ekran, krok 8). Sprawdza: otwarte okno przychodzi na nowo
# w nowym rozmiarze, następne otwierają się od razu w skali (rozmiar w pikselach ekranu = rozmiar okna × skala),
# klikanie po nazwach (opis ekranu w pikselach ekranu), każda aplikacja i każda sekcja Ustawień; w 150 % także zdjęcie
# z pendrive'a: miniatura w Plikach i Podgląd w pikselach ekranu (ostre, większe niż okno w pikselach interfejsu),
# powiększenie, Wybór pliku. Dowody: build/testy/skala-*.log, zrzuty okien build/testy/skala-<skala>-*.png (do obejrzenia
# — wzorców w skali nie ma; okna w 100 % pilnuje test-wzorce.sh). Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-900}
mkdir -p "$TESTY"; rm -f "$TESTY"/skala-*
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1
r=0

# uruchom SKALA [opcje QEMU] — QEMU w tle; log i gniazdo: $TESTY/skala-SKALA.{log,sock}
uruchom() {
    n=$1; shift
    rm -f "$TESTY/skala-$n.log" "$TESTY/skala-$n.sock"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/skala-$n.log" --monitor "$TESTY/skala-$n.sock" --czas "$CZAS" \
        --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$*" &
    QPID=$!
}
sprawdz() { # SKALA — scenariusz w Pythonie (niżej) na działającej maszynie
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/skala.py" "$TESTY/skala-$1.log" "$TESTY/skala-$1.sock" "$TESTY" \
        "$CZAS" "$1" || r=1
    zamknij_qemu "$TESTY/skala-$1.sock" $QPID
}

cat > "$K1_BUDOWA/skala.py" <<'PY'
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, S = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), int(sys.argv[5])
q = Maszyna(log, mon, out, limit, f"skala-{S}")
czekaj, sprawdz, pisz = q.czekaj, q.sprawdz, q.pisz
na_ekran = lambda v: (2 * v * S + 100) // 200  # k1_na_ekran: round(v · S / 100), halves up
# QEMU has no battery: Bateria is not on the list (test-wzorce)
SEKCJE = {"Wygląd": "wyglad", "Ekran": "ekran", "Mysz": "mysz", "Data i czas": "czas", "Hasło": "haslo",
          "Aplikacje": "aplikacje", "Miejsce": "miejsce", "Sieć": "siec", "Przeglądarka": "przegladarka",
          "Aktualizacje": "aktualizacje", "Dźwięk": "dzwiek", "Informacje": "informacje"}
# K1_APLIKACJE: title, program, on the bottom bar (else from the Start menu)
APLIKACJE = [("Zegar", "zegar", True), ("Zasoby", "zasoby", True), ("Instalator", "instalacja", False),
             ("Sklep", "sklep", False), ("Muzyka", "muzyka", False)]

if not sprawdz("pulpit gotowy, opis ekranu: pasek z „Start”",
               czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.4) and q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
W, H = q.tryb_ekranu()


def okno_w_skali(tytul, program, n_okien):
    """Its window ready at the scale, ekran's surface = its size × S, inside the screen; (x, y, w, h) on the screen."""
    g = czekaj(rf"K1-{program.upper()}: okno gotowe \((\d+)x(\d+), skala {S} %\)", czas=60)
    o = czekaj(rf"K1-EKRAN: okno \d+ \({program}\) (\d+)x(\d+) w (-?\d+),(-?\d+)", od=n_okien, czas=30)
    oczek = (na_ekran(int(g.group(1))), na_ekran(int(g.group(2)))) if g else None
    jest = tuple(int(o.group(i)) for i in (3, 4, 1, 2)) if o else None
    sprawdz(f"{tytul}: okno w {S} % — {g and g.group(1)}×{g and g.group(2)} px interfejsu → {oczek} px ekranu, "
            f"na ekranie {W}×{H}", g and o and jest[2:] == oczek and jest[0] >= 0 and jest[1] >= 0 and
            jest[0] + jest[2] <= W and jest[1] + jest[3] <= H and q.czekaj_na_element(tytul, "Zamknij", "przycisk"),
            f"{g and g.group(0)}; {o and o.group(0)}")
    return jest


def otworz(tytul, program, z_paska=True):
    n = q.ile(rf"K1-EKRAN: okno \d+ \({program}\) ")
    if z_paska:
        q.klik_w("Pasek", tytul, "ikona")
    else:
        q.klik_w("Pasek", "Start", "ikona")
        q.klik_w("Menu Start", tytul)
    return okno_w_skali(tytul, program, n)


def zamknij(tytul, z_paska=True):
    q.klik_w(tytul, "Zamknij", "przycisk")
    ok = q.czekaj_na(lambda: q.element(tytul) is None, czas=60)
    if not z_paska:  # not pinned: its icon leaves the bar, which centres again (Start moves) — wait for it
        ok = ok and q.czekaj_na(lambda: q.element("Pasek", tytul) is None, czas=30)
    return ok


def kalkulator():
    """At 100 % first; the test program asks for S once its window is there: it comes again in its new size."""
    q.klik_w("Pasek", "Kalkulator", "ikona")
    k1 = czekaj(r"K1-EKRAN: okno (\d+) \(kalkulator\) 360x(\d+) w", czas=60)
    sprawdz("Kalkulator otwarty w 100 % (360 px)", k1 and czekaj(r"K1-KALKULATOR: okno gotowe \(360x\d+, skala 100 %\)"))
    sprawdz(f"program testowy prosi o {S} %, ekran ją ustawia i wysyła klientom",
            czekaj(rf"K1-TEST: skala {S} %: prośba do ekranu wysłana", czas=60) and
            czekaj(rf"K1-EKRAN: skala interfejsu: {S} %", czas=30))
    h = na_ekran(int(k1.group(2))) if k1 else 0
    sprawdz(f"otwarte okno Kalkulatora wymienione na {S} % ({na_ekran(360)}x{h})",
            czekaj(rf"K1-KALKULATOR: okno w skali {S} % \({na_ekran(360)}x{h} px\)", czas=30) and
            czekaj(rf"K1-EKRAN: okno {k1.group(1) if k1 else 0}: powierzchnia {na_ekran(360)}x{h} w", czas=30))
    sprawdz("opis ekranu w pikselach ekranu: okno Kalkulatora w nowej szerokości",
            q.czekaj_na(lambda: (q.element("Kalkulator") or {}).get("w") == na_ekran(360), czas=30),
            str(q.element("Kalkulator"))[:200])
    for n_ in ("1", "+", "2", "="):
        q.klik_w("Kalkulator", n_, "przycisk")
    sprawdz(f"Kalkulator klikany po nazwach w {S} %: 1 + 2 = 3", czekaj(r"K1-KALKULATOR: klawisz = → 3\n", czas=20))
    q.zrzut_okna("kalkulator", "Kalkulator")
    sprawdz(f"„Zamknij” ramki trafiony w {S} %", zamknij("Kalkulator"))


def notatki():
    o = otworz("Notatki", "notatki")
    pisz("shift-s", "k", "a", "l", "a")
    sprawdz("Notatki: tekst wpisany i zapisany", czekaj(r"K1-NOTATKI: zapisano notatkę \(5 znaków\)", czas=30))
    if o:
        q.zrzut_okna("notatki", "Notatki")
    zamknij("Notatki")


def ustawienia():
    """Every section on the list, clicked by name."""
    if not otworz("Ustawienia", "ustawienia"):
        return
    for sekcja, krotko in SEKCJE.items():
        q.klik_w("Ustawienia", sekcja, "zakladka")
        ok = q.czekaj_na(lambda: (q.element("Ustawienia", sekcja, "zakladka") or {}).get("stan", 0) & 1, czas=30)
        sprawdz(f"Ustawienia → {sekcja}: wybrana po nazwie w {S} %", ok)
        q.zrzut_okna(f"ustawienia-{krotko}", "Ustawienia")
    zamknij("Ustawienia")


def pozostale():
    for tytul, program, z_paska in APLIKACJE:
        if otworz(tytul, program, z_paska):
            q.zrzut_okna(program, tytul)
        zamknij(tytul, z_paska)


def pliki_i_podglad():
    """150 %: the photo from the stick (2400×1600) imported into Obrazy — Pliki' thumbnail and Podgląd in screen px,
    Wybór pliku."""
    if not otworz("Pliki", "pliki"):
        return
    q.klik_w("Pliki", "Pendrive", "zakladka")
    sprawdz("Pliki → Pendrive: jedno zdjęcie", czekaj(r"K1-PLIKI: widok: Pendrive, 1 elementów", czas=90))
    q.klik_w("Pliki", "wiersz 1", "wiersz")
    q.klik_w("Pliki", "Importuj", "przycisk")
    sprawdz("Pliki: zdjęcie zaimportowane do Obrazów",
            czekaj(r"K1-PLIKI: import: koniec — zapisane 1 \(do Obrazów 1\)", czas=120))
    q.zrzut_okna("pliki-pendrive", "Pliki")
    q.klik_w("Pliki", "Obrazy", "zakladka")
    czekaj(r"K1-PLIKI: widok: Obrazy, 1 elementów", czas=60)
    n = q.ile(r"K1-PLIKI: miniatura: ")
    e = q.klik_w("Pliki", "wiersz 1", "wiersz")
    m = czekaj(r"K1-PLIKI: miniatura: (\d+)x(\d+)", od=n, czas=120)
    sprawdz("Pliki: miniatura zdjęcia w pikselach ekranu (wyższa niż 150 px pola w 100 %)", m and int(m.group(2)) > 150,
            m and m.group(0))
    q.zrzut_okna("pliki-zdjecie", "Pliki")
    n = q.ile(r"K1-EKRAN: okno \d+ \(podglad\) ")
    if e:
        q.dwuklik(*q.srodek(e))
    p = okno_w_skali("Podgląd", "podglad", n)
    z = czekaj(r"K1-PODGLAD: obraz: (\d+)x(\d+) \(zdjęcie 2400x1600\)", czas=120)
    sprawdz("Podgląd: zdjęcie dopasowane w pikselach ekranu — szersze niż całe okno w pikselach interfejsu (960)",
            p and z and 960 < int(z.group(1)) <= p[2] and int(z.group(2)) < p[3], z and z.group(0))
    q.zrzut_okna("podglad", "Podgląd")
    pisz("kp_add")
    m = czekaj(r"K1-PODGLAD: powiększenie 150%: widok (\d+)x(\d+)", czas=60)
    sprawdz("Podgląd: + — przybliżenie 150 % w oknie", m and z and int(m.group(1)) >= int(z.group(1)), m and m.group(0))
    q.zrzut_okna("podglad-plus", "Podgląd")
    pisz("0")
    n = q.ile(r"K1-EKRAN: okno \d+ \(wybor\) ")
    q.klik_w("Podgląd", "Otwórz…", "przycisk")
    if okno_w_skali("Wybór pliku", "wybor", n):
        q.zrzut_okna("wybor", "Wybór pliku")
    zamknij("Wybór pliku")
    zamknij("Podgląd", z_paska=False)
    zamknij("Pliki")


kalkulator()
notatki()
ustawienia()
if S == 150:
    pozostale()
    pliki_i_podglad()
else:
    if otworz("Pliki", "pliki"):
        q.zrzut_okna("pliki", "Pliki")
    zamknij("Pliki")
t_ = q.tekst()
sprawdz("brak 'Kernel panic', błędów, zablokowanych wywołań i odrzuconych komunikatów",
        "Kernel panic" not in t_ and "BŁĄD" not in t_ and "zabronione wywołanie" not in t_ and "odrzucono" not in t_)
q.koniec()
PY

# the photo for 150 %: 2400×1600 — more than the Podgląd window in interface px, less than in screen px
Z=$TESTY/skala-zrodla PEN=$TESTY/skala-pendrive.img
rm -rf "$Z" "$PEN" "$TESTY/skala-czesc.img"; mkdir -p "$Z"
python3 -I - "$Z/ZDJECIE.JPG" <<'PY' || blad "zdjęcie do testu (python3-pil)"
import sys
from PIL import Image, ImageDraw
im = Image.new("RGB", (2400, 1600))
d = ImageDraw.Draw(im)
for y in range(1600):  # the evening sky: terracotta to blue
    t = y / 1599
    d.line([(0, y), (2399, y)], fill=(int(204 - 140 * t), int(120 - 40 * t), int(92 + 90 * t)))
for x in range(0, 2400, 100):  # a grid: one pixel lines show whether the picture is sharp
    d.line([(x, 0), (x, 1599)], fill=(250, 245, 235))
for y in range(0, 1600, 100):
    d.line([(0, y), (2399, y)], fill=(250, 245, 235))
d.ellipse([900, 500, 1500, 1100], fill=(245, 200, 120), outline=(40, 30, 30), width=6)
im.save(sys.argv[1], "JPEG", quality=92)
PY
mformat -C -i "$TESTY/skala-czesc.img" -F -c 8 -T 253952 :: || blad "mformat"
mcopy -i "$TESTY/skala-czesc.img" "$Z/ZDJECIE.JPG" ::
truncate -s 128M "$PEN"
printf 'label: dos\nstart=2048, size=253952, type=c\n' | sfdisk -q "$PEN" >/dev/null || blad "sfdisk (pendrive)"
dd if="$TESTY/skala-czesc.img" of="$PEN" bs=512 seek=2048 conv=notrunc status=none
rm -rf "$Z" "$TESTY/skala-czesc.img"

# skala SZERxWYS [dysk dodatkowy] — a run: its own empty data disk (GPT, „K1-DANE”) and the disk-mark of the scale
skala() {
    s=$1 tryb=$2; shift 2
    DANE=$TESTY/skala-$s-dane.img ZNAK=$TESTY/skala-$s-znak.img
    dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
    printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
    dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
    echo "[k1] test skali: $s % na ekranie $tryb"
    uruchom "$s" -drive if=none,id=dane,file="$DANE",format=raw -device ide-hd,drive=dane,bus=ide.0 \
        -drive if=none,id=znak,file="$ZNAK",format=raw,readonly=on \
        -device virtio-blk-pci,drive=znak,serial=k1-test-opis-s"$s",addr=0x1e \
        -global VGA.xres="${tryb%x*}" -global VGA.yres="${tryb#*x}" -global VGA.vgamem_mb=64 "$@"
    sprawdz "$s"
    rm -f "$DANE" "$ZNAK"
}
# 150 %: 1920×1200 (QEMU's VGA: its preferred mode, memory for two buffers), every application and the stick
skala 150 1920x1200 -device qemu-xhci,id=xhci -drive if=none,id=pendrive,file="$PEN",format=raw \
    -device usb-storage,id=pen,bus=xhci.0,drive=pendrive
# 125 % (the 4 px grid on 5 screen px) and 75 % (on 3): Ustawienia, Notatki, Pliki
skala 125 1920x1080
skala 75 1280x800
rm -f "$PEN"
if [ $r -eq 0 ]; then info "skala: wszystko zaliczone (zrzuty: $TESTY/skala-*.png)"; else echo "[k1] skala: BŁĄD (logi: $TESTY/skala-*.log)"; fi
exit $r
