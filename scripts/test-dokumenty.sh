#!/bin/sh
# Test 0.30.0 (ADR 0117; powtarzalny): ZDJĘCIA I DOKUMENTY — to, co K1 pokazuje z plików użytkownika. Pendrive z FAT32
# (mtools), opis ekranu (dysk „k1-test-opis”) — klikanie po nazwach.
#   1. import: zdjęcie 4800 × 3200, dokumenty biurowe, teksty w starych kodowaniach
#   2. Pliki: miniatura z podglądu zapisanego w dokumencie (ODT — PNG, PPTX — JPEG); NEGATYWNY: DOCX bez podglądu ma ikonę,
#      „Ustaw jako tapetę” tylko przy zdjęciu
#   3. Notatki: Windows-1250, UTF-16 i tekst 300 KB — polskie litery, stopka mówi o kodowaniu, zmiana zapisuje się w UTF-8;
#      pismo japońskie, chińskie, koreańskie i kolorowe emoji (0.31.0, ADR 0123)
#   4. Podgląd: powiększone zdjęcie pokazuje własne piksele (pasy co jeden piksel, których obraz na całe okno już nie ma),
#      także po obróceniu
#   5. przeciąganie z listy Plików na okno: tekst na Notatki, zdjęcie na Podgląd; NEGATYWNE: zdjęcie na Notatki, dwa pliki naraz
#   6. nazwy i treść plików nie trafiają do logu; brak awarii i odrzuconych komunikatów
# Dowody: build/testy/dokumenty.log, zrzuty build/testy/dokumenty-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-900}
LOG=$TESTY/dokumenty.log MON=$TESTY/dokumenty.sock OBR=$TESTY/dokumenty-obrazy
mkdir -p "$OBR/pliki"; rm -f "$LOG" "$MON" "$TESTY"/dokumenty-*.png "$OBR"/pliki/*
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1

echo "[k1] test dokumenty (0.30.0): miniatury dokumentów, stare kodowania, ostre powiększenie, przeciąganie na okna"
python3 -I - "$OBR/pliki" <<'PY' || blad "pliki do testu (python3-pil)"
import io, sys, zipfile
from PIL import Image
p = sys.argv[1]
# the middle of the photo: stripes one pixel wide; shrunk to the window they are one grey
im = Image.new("RGB", (4800, 3200), (120, 150, 190))
pasy = Image.new("RGB", (2, 1))
pasy.putdata([(0, 0, 0), (255, 255, 255)])
kafel = Image.new("RGB", (1200, 1))
for x in range(0, 1200, 2):
    kafel.paste(pasy, (x, 0))
for y in range(1200, 2000):
    im.paste(kafel, (1800, y))
im.save(f"{p}/Widok.png", "PNG", compress_level=1)


def strona(kolor, w, h, rodzaj):
    b = io.BytesIO()
    s = Image.new("RGB", (w, h), (255, 255, 255))
    s.paste(kolor, (w // 8, h // 8, w - w // 8, h // 3))
    s.save(b, rodzaj)
    return b.getvalue()


def odf(nazwa, podglad):
    with zipfile.ZipFile(f"{p}/{nazwa}", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/vnd.oasis.opendocument.text", zipfile.ZIP_STORED)
        z.writestr("content.xml", "<office:document-content/>")
        z.writestr("Thumbnails/thumbnail.png", podglad)


def office(nazwa, rodzaj, glowny, podglad):
    with zipfile.ZipFile(f"{p}/{nazwa}", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", '<?xml version="1.0"?><Types><Override ContentType="application/vnd.openxmlformats-'
                   f'officedocument.{rodzaj}.main+xml" PartName="/{glowny}"/></Types>')
        z.writestr("_rels/.rels", "<Relationships/>")
        z.writestr(glowny, "<p/>")
        if podglad:
            z.writestr("docProps/thumbnail.jpeg", podglad)


odf("Raport.odt", strona((200, 90, 60), 181, 256, "PNG"))
office("Slajdy.pptx", "presentationml.presentation", "ppt/presentation.xml", strona((60, 110, 200), 256, 144, "JPEG"))
office("Umowa.docx", "wordprocessingml.document", "word/document.xml", None)
tekst = "Zażółć gęślą jaźń\r\n\tz tabulatorem\r\nŻółw, „cudzysłów” – koniec\r\n"
open(f"{p}/Aneks.txt", "wb").write(tekst.encode("cp1250"))
open(f"{p}/Bilans.txt", "wb").write(tekst.encode("utf-16"))
open(f"{p}/Znaki.txt", "wb").write("日本語のノート 中文笔记 한국어 메모\nрусский ελληνικά\n😀🎉🚀🍓😀🎉🚀🍓\n".encode())
open(f"{p}/Cennik.txt", "wb").write(b"".join(b"Pozycja %d: opis towaru i jego cena\n" % i for i in range(8000)))
PY
DLUGI=$(stat -c %s "$OBR/pliki/Cennik.txt")
FAT=$OBR/fat32.img DANE=$OBR/dane.img ZNAK=$OBR/znak.img CZESC=$OBR/czesc.img
: > "$CZESC"; truncate -s 260M "$CZESC"
mformat -i "$CZESC" -F -v "TEST" :: || blad "mformat"
mcopy -i "$CZESC" "$OBR"/pliki/* ::/ || blad "mcopy"
: > "$FAT"; truncate -s 262M "$FAT"
printf 'label: dos\nstart=2048, size=532480, type=c\n' | sfdisk -q "$FAT" >/dev/null || blad "sfdisk (FAT32)"
dd if="$CZESC" of="$FAT" bs=512 seek=2048 conv=notrunc,sparse status=none
: > "$DANE"; truncate -s 512M "$DANE"
printf 'label: gpt\nstart=2048, size=1044480, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none

"$K1_REPO/scripts/uruchom-qemu.sh" --log "$LOG" --monitor "$MON" --czas "$CZAS" \
    --obraz "$K1_WYNIK/rdzen-test.squashfs" --pamiec 2048 \
    --qemu "-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e
            -drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0
            -device qemu-xhci,id=xhci -drive if=none,id=fat,file=$FAT,format=raw
            -device usb-storage,id=pen1,bus=xhci.0,drive=fat" &
QPID=$!
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" "$DLUGI" <<'PY' || r=1
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, dlugi = sys.argv[1:6]
q = Maszyna(log, mon, out, float(limit), "dokumenty")
czekaj, sprawdz, ile = q.czekaj, q.sprawdz, q.ile
W = r"K1-PLIKI: widok: ([^,]+), (\d+) elementów"


def widok(akcja, miejsce, ile_, czas=60):
    """`akcja`, then Pliki show `miejsce` with `ile_` entries."""
    n = ile(W)
    akcja()
    for _ in range(6):
        m = czekaj(W, od=n, czas=czas)
        if m and m.group(1) == miejsce and int(m.group(2)) == ile_:
            return True
        n += 1
    return False


def dwuklik_w(nr):
    e = q.czekaj_na_element("Pliki", f"wiersz {nr}")
    if e:
        q.dwuklik(*q.srodek(e))


def nowy(wzor, akcja, czas=60):
    """`akcja`, then a new line `wzor`."""
    n = ile(wzor)
    akcja()
    return czekaj(wzor, od=n, czas=czas)


def z_menu(nazwa):
    q.klik_w("Pasek", "Start", czas=30)
    q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)
    q.przewin_do("Menu Start", nazwa)
    q.klik_w("Menu Start", nazwa)


def na_wierzch(okno):
    q.klik_w("Pasek", okno)


if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()

# 1. rows on the stick, by name: Aneks.txt, Bilans.txt, Cennik.txt, Raport.odt, Slajdy.pptx, Umowa.docx, Widok.png, Znaki.txt
z_menu("Pliki")
sprawdz("Pliki otwarte, pendrive na miejscu", q.czekaj_na_element("Pliki", "Pendrive", czas=60) and
        czekaj(r"K1-PLIKI: pendrive 1: czytnik gotowy", czas=60))
sprawdz("pendrive: 8 plików", widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 8))
sprawdz("import: 8 plików, zdjęcie do Obrazów",
        nowy(r"K1-PLIKI: import: koniec — zapisane 8 \(do Obrazów 1\)", lambda: q.klik_w("Pliki", "Importuj wszystkie"), 180))

# 2. previews kept in documents
sprawdz("Dokumenty: 7 plików", widok(lambda: q.klik_w("Pliki", "Dokumenty"), "Dokumenty", 7))
MIN = r"K1-PLIKI: miniatura: (\d+)x(\d+)"
m = nowy(MIN, lambda: q.klik_w("Pliki", "wiersz 4"))
sprawdz("ODT: podgląd z dokumentu, strona pionowa, przez dekoder w klatce", m and int(m.group(1)) < int(m.group(2)), m and m.group(0))
q.zrzut("odt")
sprawdz("NEGATYWNY: przy dokumencie nie ma „Ustaw jako tapetę”", q.element("Pliki", "Ustaw jako tapetę") is None)
m = nowy(MIN, lambda: q.klik_w("Pliki", "wiersz 5"))
sprawdz("PPTX: podgląd z dokumentu, slajd poziomy", m and int(m.group(1)) > int(m.group(2)), m and m.group(0))
q.zrzut("pptx")
n = ile(MIN)
q.klik_w("Pliki", "wiersz 6")
sprawdz("NEGATYWNY: DOCX bez podglądu — dekoder odmawia, zostaje ikona",
        czekaj(r"K1-PLIKI: obraz: dekoder nie odczytał pliku", czas=60) and ile(MIN) == n)
q.zrzut("docx")

# 3. old encodings, a long text
OTW = r"K1-NOTATKI: otwarto (?:plik|notatkę) \((\d+) B\)"  # a file saved in Notatki before is a note of its list
m = nowy(r"K1-NOTATKI: plik otwarty z Plików", lambda: dwuklik_w(1))  # it starts with the file, so no "otwarto plik"
sprawdz("Windows-1250 → Notatki", m and czekaj(r"K1-NOTATKI: tekst w kodowaniu Windows-1250", czas=30))
q.zrzut("windows1250")
q.klik_w("Pasek", "Pliki")
m = nowy(OTW, lambda: dwuklik_w(2))
sprawdz("UTF-16 → Notatki", m and czekaj(r"K1-NOTATKI: tekst w kodowaniu UTF-16", czas=30), m and m.group(0))
sprawdz("zmiana zapisuje się", nowy(r"K1-NOTATKI: zapisano notatkę", lambda: q.pisz("x"), 30))
q.klik_w("Pasek", "Pliki")
m = nowy(OTW, lambda: dwuklik_w(3), 90)
sprawdz("tekst 300 KB → Notatki, cały", m and m.group(1) == dlugi, m and m.group(0))
q.zrzut("dlugi")
n = ile(r"K1-NOTATKI: zapisano notatkę")
q.pisz("y", "ret")
sprawdz("zmiana długiego tekstu zapisuje się cała", (m := czekaj(r"K1-NOTATKI: zapisano notatkę \((\d+) znaków\)", od=n, czas=60)) and
        int(m.group(1)) > int(dlugi) - 1000, m and m.group(0))


def kolorowe(w, h, px):
    """Yellow and red pixels of emoji in the window of Notatki (its own colours are greys and one terracotta)."""
    o = q.element("Notatki")
    if not o:
        return 0
    zolte = czerwone = 0
    for y in range(o["y"] + 40, min(o["y"] + o["h"], h)):
        for x in range(o["x"], min(o["x"] + o["w"], w)):
            r, g, b = px(x, y)
            zolte += r > 230 and g > 170 and b < 110
            czerwone += r > 200 and g < 70 and b < 90
    return min(zolte, czerwone)


q.klik_w("Pasek", "Pliki")
m = nowy(OTW, lambda: dwuklik_w(7))
sprawdz("tekst z emoji → Notatki: kolorowe znaki na ekranie",
        m and (ile_px := kolorowe(*q.zrzut("znaki", gdy=lambda w, h, px: kolorowe(w, h, px) > 20, czas=30))) > 20, m and m.group(0))


# 4. the photo's own pixels
def pasy(w, h, px, w_dol=False):
    """The most changes between black and white along one row (`w_dol`: column) of the middle of the screen."""
    naj, (dl, szer) = 0, (h, w) if w_dol else (w, h)
    for y in range(szer * 3 // 8, szer * 5 // 8, 20):
        zmian, bylo = 0, None
        for x in range(dl // 4, dl * 3 // 4):
            z = (px(y, x) if w_dol else px(x, y))[0]
            if z < 40 or z > 215:
                zmian += bylo is not None and (z > 128) != bylo
                bylo = z > 128
        naj = max(naj, zmian)
    return naj


q.klik_w("Pasek", "Pliki")
sprawdz("Obrazy: zdjęcie", widok(lambda: q.klik_w("Pliki", "Obrazy"), "Obrazy", 1))
sprawdz("„Ustaw jako tapetę” przy zdjęciu", nowy(MIN, lambda: q.klik_w("Pliki", "wiersz 1"), 120) and
        q.czekaj_na_element("Pliki", "Ustaw jako tapetę", czas=30))
sprawdz("zdjęcie 4800x3200 → Podgląd", nowy(r"K1-PODGLAD: obraz: \d+x\d+ \(zdjęcie 4800x3200\)", lambda: dwuklik_w(1), 180))
OSTRY = r"K1-PODGLAD: ostry fragment: (\d+)x(\d+) ze zdjęcia 4800x3200"
for i in range(9):
    nowy(r"K1-PODGLAD: powiększenie", lambda: q.pisz("kp_add"), 20)
m = czekaj(r"K1-PODGLAD: powiększenie (\d+)%", od=ile(r"K1-PODGLAD: powiększenie") - 1, czas=5)
sprawdz("powiększenie sięga do pikseli zdjęcia (ponad 800 %)", m and int(m.group(1)) >= 1200, m and m.group(0))
n = ile(OSTRY)
m = czekaj(OSTRY, od=max(0, n - 1), czas=180)
sprawdz("powiększony fragment dochodzi w pikselach zdjęcia", m, m and m.group(0))
ile_pasow = pasy(*q.zrzut("ostry", gdy=lambda w, h, px: pasy(w, h, px) > 60, czas=60))
sprawdz("na ekranie widać pasy szerokie na jeden piksel zdjęcia", ile_pasow > 60, f"zmian w wierszu: {ile_pasow}")
n = ile(OSTRY)
q.pisz("r")
for i in range(9):
    nowy(r"K1-PODGLAD: powiększenie", lambda: q.pisz("kp_add"), 20)
ile_pasow = pasy(*q.zrzut("obrocony", gdy=lambda w, h, px: pasy(w, h, px, True) > 40, czas=90), True)
sprawdz("obrócone zdjęcie: ostry fragment, pasy leżą", czekaj(OSTRY, od=n, czas=180) and ile_pasow > 40, f"zmian w kolumnie: {ile_pasow}")
q.pisz("0")


# 5. files dropped on windows
def przesun_okno(nazwa, dx, dy):
    o = q.element(nazwa)
    if o:
        q.przeciagnij(o["x"] + o["w"] // 2, o["y"] + 14, o["x"] + o["w"] // 2 + dx, o["y"] + 14 + dy)


def punkt(cel):
    """A place in window `cel` that Pliki do not cover."""
    c, p = q.element(cel), q.element("Pliki")
    e = q.element("Pasek")
    dol = e["y"] if e else 700
    for y in range(min(c["y"] + c["h"], dol) - 30, c["y"] + 60, -20):
        for x in range(c["x"] + 30, c["x"] + c["w"] - 20, 20):
            if not (p["x"] - 10 <= x <= p["x"] + p["w"] + 10 and p["y"] - 10 <= y <= p["y"] + p["h"] + 10) and 10 < x < 1270:
                return x, y
    return None


def upusc(nr, cel):
    a, c = q.czekaj_na_element("Pliki", f"wiersz {nr}"), punkt(cel)
    if not (a and c):
        return sprawdz(f"miejsce w oknie „{cel}” obok Plików", False)
    return q.przeciagnij(*q.srodek(a), *c, krokow=6)


UP = r"K1-EKRAN: przeciąganie między oknami: plik do otwarcia w oknie \d+ \(%s\)"
ODM = r"K1-EKRAN: przeciąganie między oknami: upuszczono na okno aplikacji — odmowa"
przesun_okno("Podgląd", 280, 60)
na_wierzch("Pliki")
przesun_okno("Pliki", -90, -20)
sprawdz("zdjęcie upuszczone na okno Podglądu: otwiera się w nim",
        nowy(UP % "podglad", lambda: upusc(1, "Podgląd"), 30) and
        czekaj(r"K1-PLIKI: plik otwierany w aplikacji Podgląd", od=1, czas=30))
przesun_okno("Podgląd", -280, -20)  # in front since the drop; its "Zamknij" was past the edge of the screen
q.czekaj_na_element("Podgląd", "Zamknij")
q.zamknij("Podgląd")
na_wierzch("Notatki")
przesun_okno("Notatki", 280, 150)
na_wierzch("Pliki")
sprawdz("Dokumenty: 7 plików", widok(lambda: q.klik_w("Pliki", "Dokumenty"), "Dokumenty", 7))
m = nowy(OTW, lambda: upusc(1, "Notatki"), 60)
sprawdz("tekst upuszczony na okno Notatek: otwiera się w nim", m and czekaj(UP % "notatki", czas=30), m and m.group(0))
na_wierzch("Pliki")
q.klik_w("Pliki", "wiersz 1")
q.klik_z("ctrl", *q.srodek(q.czekaj_na_element("Pliki", "wiersz 2")))
n = ile(OTW)
sprawdz("NEGATYWNY: dwa pliki na okno Notatek — odmowa, nic się nie otwiera",
        nowy(ODM, lambda: upusc(1, "Notatki"), 30) and q.cisza(OTW, 3) and ile(OTW) == n)
sprawdz("Obrazy: zdjęcie", widok(lambda: q.klik_w("Pliki", "Obrazy"), "Obrazy", 1))
n = ile(OTW)
sprawdz("NEGATYWNY: zdjęcie na okno Notatek — odmowa przy kursorze, nic się nie otwiera",
        nowy(ODM, lambda: upusc(1, "Notatki"), 30) and q.cisza(OTW, 3) and ile(OTW) == n)

# 6.
t = q.tekst()
sprawdz("nazwy i treść plików nie trafiają do logu",
        not re.search(r"Aneks|Bilans|Cennik|Raport|Slajdy|Umowa|Widok\.png|Znaki\.txt|日本|Pozycja|gęślą|cudzysłów", t))
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID
if [ $r -eq 0 ]; then info "dokumenty: OK"; else echo "[k1] dokumenty: BŁĄD (log: $LOG)"; fi
exit $r
