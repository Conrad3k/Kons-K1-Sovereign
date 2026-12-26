#!/bin/sh
# Test 0.17.5 (ADR 0084; powtarzalny): MUZYKA — aplikacja Muzyka, dekoder muzyki w klatce i usługa dźwięku, z kartą
# Intel HD Audio w QEMU, której dźwięk QEMU zapisuje do pliku WAV (jak test-dzwiek.sh). Dysk K1-DANE (testy/host/
# notatki_w_plikach.c, tryb --muzyka) ma w folderze Muzyka pięć utworów: dwa razy ton 1 kHz razem z 30 kHz, których przy
# 48 kHz zapisać się nie da, w WAV 24 bity z tagami RIFF INFO (Hi-Res Lossless) — 20 s w 96 kHz i 4 s w 192 kHz (tu jeszcze
# 60 kHz); FLAC 24 bity / 96 kHz i MP3 z korpusu testów na hoście (testy/host/korpus-muzyka) oraz uszkodzony FLAC (nagłówek
# prawdziwy, dalej śmieci). MP3 dostaje okładkę 2,5 MiB przed tagami (0.30.2). Skrypt otwiera Muzykę z menu Start (opis ekranu, dysk „k1-test-opis-muzyki”):
# biblioteka — 5 utworów, wszystkie opisane (dekoder po kolei w trybie OPIS), albumy i wiersze w opisie ekranu;
# NEGATYWNY: uszkodzony plik — komunikat w oknie, dekoder kończy się, Muzyka żyje; ton — „gra: … Hi-Res Lossless”,
# pauza (Spacja) i „gra dalej”, koniec utworu, sam zaczyna się następny. 0.30.0 (ADR 0118): w głośnikach karta gra 48 kHz;
# potem otwarte okno Kalkulatora to znak dla programu testowego — „podłącza” słuchawki (karta w QEMU nie ma gniazda) i
# wyłącza ich scenę, a te same utwory grają w 96 kHz: pierwszy bez przeliczania, drugi w połowie swojej częstotliwości
# (tej karty na 192 kHz nie stać). Potem plik WAV (96 kHz): po 24 s tonu 1 kHz; w głośnikach bez 30 kHz, w słuchawkach
# z 30 kHz tak głośnym jak w pliku; 60 kHz nigdzie nie wraca jako 36 kHz. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
WAV=$TESTY/muzyka.wav
mkdir -p "$TESTY"
rm -f "$TESTY"/muzyka-*.png "$TESTY/muzyka.log" "$TESTY/muzyka.sock" "$WAV"
r=0

cat > "$K1_BUDOWA/muzyka.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
q = Maszyna(log, mon, out, limit, "muzyka")
M = "Muzyka"

if not q.sprawdz("pulpit gotowy, opis ekranu", q.czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.5) and
                 q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
q.sprawdz("usługa dźwięku ma kartę", q.czekaj(r"K1-DZWIEK: karta \d+, urządzenie \d+: odtwarzanie", czas=60))
# Kons Spatial Audio is on from the start (0.13.0): the tone stays 1 kHz through it — the file is checked by frequency
q.klik_w("Pasek", "Start", czas=20)
q.czekaj_na_element("Menu Start", "Wyłącz", czas=20)
q.sprawdz("menu Start: „Muzyka”", q.przewin_do("Menu Start", M))
q.klik_w("Menu Start", M)
q.sprawdz("Muzyka otwarta: kanał do skarbca, do usługi dźwięku",
          q.czekaj_na_element(M, "Otwórz…", czas=120) and q.czekaj(r"K1-MUZYKA: dźwięk: kanał do usługi dźwięku", czas=60))
b = q.czekaj(r"K1-MUZYKA: biblioteka: 5 utworów \(5 opisanych\)", czas=180)
q.sprawdz("biblioteka: 5 utworów, wszystkie opisane przez dekoder (OPIS, po kolei)", b,
          " ‖ ".join(re.findall(r"K1-MUZYKA: biblioteka: [^\n]*", q.tekst())[-3:]))
q.sprawdz("MP3 z okładką 2,5 MiB przed tagami i dźwiękiem: dekoder prosi o 3 kawałki, dostaje je i zna długość",
          q.ile(r"K1-DEKODER_MUZYKI: Muzyka MP3: opis za dużą okładką — potrzebne kawałki: 3") == 1 and
          q.ile(r"K1-DEKODER_MUZYKI: Muzyka MP3: opis \(44100 Hz, 1 s\)") == 1)
q.sprawdz("dekoder muzyki: jeden proces na utwór (5 opisów), każdy kończy się sam (kod 0)",
          q.ile(r"K1-DEKODER_MUZYKI: Muzyka [^:]+: opis \(") == 5 and
          q.ile(r"K1-NADZORCA: dekoder_muzyki zakończył pracę, kod 0") >= 5 and
          q.ile(r"K1-NADZORCA: dekoder_muzyki zakończył pracę, kod [1-9]") == 0)
# The order (kolejnosc.c): "Kons K1" (the tones: 1, 2) < "Nieznany wykonawca" (the damaged file) < "Zespół K1" (the corpus)
q.sprawdz("albumy i utwory w opisie ekranu (3 albumy, 5 wierszy)",
          q.czekaj_na(lambda: all(q.element(M, f"album {i}") for i in (1, 3, 4)) and  # by the first track of each
                      all(q.element(M, f"utwór {i}") for i in (1, 2, 3, 4, 5)), czas=30))
q.zrzut("biblioteka", gdy=lambda w, h, px: True)

# "Otwórz…" (#18): the skarbiec lets Muzyka ask for the file picker (music only); Esc — cancelled, Muzyka lives on
n_p, n_a = q.ile(r"K1-WYBOR: prośba: aplikacja 11"), q.ile(r"K1-MUZYKA: okno wyboru pliku: anulowano")
q.klik_w(M, "Otwórz…")
ok = q.czekaj(r"K1-WYBOR: prośba: aplikacja 11, typ 0, rodzina [1-9]", od=n_p, czas=60)
q.zrzut("otworz", gdy=lambda w, h, px: True)
q.pisz("esc")
q.sprawdz("„Otwórz…”: okno wyboru pliku z samą muzyką; Esc — anulowano",
          ok and q.czekaj(r"K1-MUZYKA: okno wyboru pliku: anulowano", od=n_a, czas=30) and
          q.ile(r"K1-MUZYKA: skarbiec odmówił \(komunikat") == 0)

n = n_b = q.ile(r"K1-MUZYKA: błąd utworu")
q.klik_w(M, "utwór 3")
q.sprawdz("NEGATYWNY: uszkodzony FLAC — „błąd utworu”, Muzyka żyje",
          q.czekaj(r"K1-MUZYKA: gra: utwór 3 z 5 \(Muzyka FLAC", czas=30) and
          q.czekaj(r"K1-MUZYKA: błąd utworu", od=n, czas=120) and
          q.czekaj(r"K1-DEKODER_MUZYKI: Muzyka FLAC: nie da się odczytać", czas=10) and q.element(M, "Otwórz…"))
q.zrzut("blad", gdy=lambda w, h, px: True)

q.klik_w(M, "utwór 1")
q.sprawdz("ton: WAV 24 bity / 96 kHz — plakietka „Hi-Res Lossless”",
          q.czekaj(r"K1-MUZYKA: gra: utwór 1 z 5 \(Muzyka WAV, Hi-Res Lossless\)", czas=30))
# the tone is 20 s: the pause comes at once after the start (with KVM a 4 s tone ended before the Space — CI, 0.17.5);
# the decoder goes on while it is paused
q.sprawdz("gra od pierwszej części", q.czekaj(r"K1-MUZYKA: gra: start", czas=120))
q.sprawdz("przycisk „Wstrzymaj” w odtwarzaczu", q.czekaj_na_element(M, "Wstrzymaj", czas=30))
q.zrzut("gra", gdy=lambda w, h, px: True)
n = q.ile(r"K1-MUZYKA: pauza")
q.pisz("spc")
q.sprawdz("Spacja: pauza, „Odtwórz”", q.czekaj(r"K1-MUZYKA: pauza", od=n, czas=30) and
          q.czekaj_na_element(M, "Odtwórz", czas=30))
q.sprawdz("dekoder: całość w częściach (także w pauzie)",
          q.czekaj(r"K1-MUZYKA: zdekodowano: 20 s w \d+ częściach", czas=120))
q.klik_w(M, "Odtwórz")
q.sprawdz("„Odtwórz”: gra dalej", q.czekaj(r"K1-MUZYKA: gra dalej", czas=30))
q.sprawdz("koniec utworu (ton do końca), dekoder kończy się kodem 0",
          q.czekaj(r"K1-MUZYKA: koniec utworu", czas=120) and
          q.ile(r"K1-NADZORCA: dekoder_muzyki zakończył pracę, kod [1-9]") == 0)

# 0.30.0 (ADR 0118): the rate of the file — in the speakers 48 kHz, in the headphones the file's own
KARTA = r"K1-MUZYKA: utwór %d Hz, karta %d Hz%s"
BEZ = " — bez przeliczania"
q.sprawdz("głośniki: strumień 96 kHz, karta zostaje przy 48 kHz",
          q.czekaj(r"K1-DZWIEK: klient Muzyka: strumień otwarty \(zmiennoprzecinkowy, 96000 Hz\)", czas=10) and
          q.czekaj(KARTA % (96000, 48000, r"\n"), czas=10) and q.ile(r"K1-DZWIEK: karta gra w ") == 0)
q.sprawdz("sam zaczyna się drugi utwór (192 kHz) — też 48 kHz", q.czekaj(KARTA % (192000, 48000, r"\n"), czas=60))
e = q.element(M, "jakość")
q.idz(*q.srodek(e))
q.zrzut("glosniki", gdy=lambda w, h, px: True)
q.sprawdz("po nim uszkodzony: granie się kończy", q.czekaj(r"K1-MUZYKA: błąd utworu", od=n_b + 1, czas=120))


def z_menu(nazwa):
    q.klik_w("Pasek", "Start", czas=20)
    q.czekaj_na_element("Menu Start", "Wyłącz", czas=20)
    q.przewin_do("Menu Start", nazwa)
    q.klik_w("Menu Start", nazwa)


z_menu("Kalkulator")
q.sprawdz("słuchawki „podłączone”, ich scena wyłączona", q.czekaj(r"K1-TEST: dźwięk: słuchawki bez sceny — są", czas=60))
q.klik_w("Kalkulator", "Zamknij")
q.klik_w(M, "utwór 1")
q.sprawdz("słuchawki: karta gra w 96 kHz, utwór bez przeliczania",
          q.czekaj(r"K1-DZWIEK: karta gra w 96000 Hz", czas=60) and q.czekaj(KARTA % (96000, 96000, BEZ), czas=30))
q.idz(*q.srodek(e))
q.zrzut("sluchawki", gdy=lambda w, h, px: True)
q.sprawdz("192 kHz, których karta nie umie — połowa: 96 kHz",
          q.czekaj(r"K1-DZWIEK: karta nie gra w 192000 Hz", czas=120) and q.czekaj(KARTA % (192000, 96000, r"\n"), czas=30))
q.zrzut("polowa", gdy=lambda w, h, px: True)
q.sprawdz("granie się kończy, cisza: karta wraca do 48 kHz i zasypia",
          q.czekaj(r"K1-MUZYKA: błąd utworu", od=n_b + 2, czas=120) and
          q.czekaj(r"K1-DZWIEK: cisza: karta uśpiona", od=q.ile(r"K1-DZWIEK: cisza: karta uśpiona"), czas=60))
q.czysty_log()
q.koniec()
PY

[ -x "$K1_BUDOWA/obj/notatki_w_plikach" ] || make -C "$K1_REPO" -s BUDOWA="$K1_BUDOWA" "$K1_BUDOWA/obj/notatki_w_plikach" >/dev/null
UTWORY=$TESTY/muzyka-utwory
rm -rf "$UTWORY"; mkdir -p "$UTWORY"
cp "$K1_REPO/testy/host/korpus-muzyka/proba.flac" "$K1_REPO/testy/host/korpus-muzyka/proba.mp3" "$UTWORY/"
python3 -I - "$UTWORY" <<'PY'
import math, os, random, struct, sys
d = sys.argv[1]


def info(*pola):
    b = b"INFO"
    for k, v in pola:
        t = v.encode() + b"\0"
        t += b"\0" * (len(t) % 2)
        b += k + struct.pack("<I", len(t)) + t
    return b"LIST" + struct.pack("<I", len(b)) + b


def tony(plik, nr, czest, sekundy, *skladowe):
    """The tones (Hz, amplitude of the full scale) together, 24 bits, stereo — Hi-Res Lossless"""
    okres = bytearray()  # every tone is whole in 1 ms: that is repeated
    for i in range(czest // 1000):
        s = struct.pack("<i", int(round(8388607 * sum(a * math.sin(2 * math.pi * hz * i / czest) for hz, a in skladowe))))[:3]
        okres += s + s
    probki = bytes(okres) * (1000 * sekundy)
    fmt = struct.pack("<HHIIHH", 1, 2, czest, czest * 6, 6, 24)
    tagi = info((b"INAM", f"Ton {czest // 1000} kHz"), (b"IART", "Kons K1"), (b"IPRD", "Próby dźwięku"), (b"ITRK", nr))
    tresc = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + tagi + b"data" + struct.pack("<I", len(probki)) + probki
    open(os.path.join(d, plik), "wb").write(b"RIFF" + struct.pack("<I", len(tresc)) + tresc)


tony("ton.wav", "1", 96000, 20, (1000, 0.4), (30000, 0.2))
tony("ton192.wav", "2", 192000, 4, (1000, 0.4), (30000, 0.1), (60000, 0.3))
# damaged: the FLAC's own header (its STREAMINFO, made the last block: no tags), then bytes of nothing (fixed: the same
# every run)
naglowek = bytearray(open(os.path.join(d, "proba.flac"), "rb").read()[:42])
naglowek[4] |= 0x80
random.seed(17)
open(os.path.join(d, "uszkodzony.flac"), "wb").write(bytes(naglowek) + bytes(random.randrange(256) for _ in range(60000)))
# 0.30.2: a cover of 2.5 MiB in the MP3 before its texts and its sound: the first piece of the file is the cover alone
mp3, OKL = open(os.path.join(d, "proba.mp3"), "rb").read(), 5 << 19
siedem = lambda v: bytes(v >> 21 - 7 * i & 0x7f for i in range(4))
tag = sum(b << 21 - 7 * i for i, b in enumerate(mp3[6:10])) + 10 + OKL
apic = b"APIC" + (siedem(OKL) if mp3[3] == 4 else struct.pack(">I", OKL)) + bytes(2 + OKL)
open(os.path.join(d, "proba.mp3"), "wb").write(mp3[:6] + siedem(tag) + apic + mp3[10:])
PY
DANE=$TESTY/muzyka-dane.img
rm -f "$DANE.czesc"; truncate -s $((120000 * 512)) "$DANE.czesc"
"$K1_BUDOWA/obj/notatki_w_plikach" "$DANE.czesc" --muzyka "$UTWORY/ton.wav" "$UTWORY/ton192.wav" "$UTWORY/uszkodzony.flac" "$UTWORY/proba.flac" \
    "$UTWORY/proba.mp3" >/dev/null || { echo "[k1] muzyka: nie da się zapisać dysku K1-DANE"; exit 1; }
dd if=/dev/zero of="$DANE" bs=1M count=64 status=none
printf 'label: gpt\nstart=2048, size=120000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if="$DANE.czesc" of="$DANE" bs=512 seek=2048 conv=notrunc status=none; rm -f "$DANE.czesc"

info "test muzyki: QEMU z kartą Intel HD Audio, dźwięk do pliku WAV, pięć utworów w skarbcu"
ZNAK=$TESTY/muzyka-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
SPRZET="-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis-muzyki,addr=0x1e"
SPRZET="$SPRZET -drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0"
SPRZET="$SPRZET -audiodev wav,id=dz,path=$WAV,out.frequency=96000,out.channels=2,out.format=s16"
SPRZET="$SPRZET -device ich9-intel-hda,id=hda -device hda-output,audiodev=dz,bus=hda.0"
"$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/muzyka.log" --monitor "$TESTY/muzyka.sock" --czas "$CZAS" \
    --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$SPRZET" &
QPID=$!
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/muzyka.py" "$TESTY/muzyka.log" "$TESTY/muzyka.sock" "$TESTY" "$CZAS" || r=1
zamknij_qemu "$TESTY/muzyka.sock" $QPID

info "test muzyki: plik WAV — co zagrała karta"
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$WAV" <<'PY' || r=1
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
import k1dzwiek
k1dzwiek.CZESTOTLIWOSC = CZEST = 96000
s = k1dzwiek.probki(sys.argv[1])
if s is None:
    sys.exit(1)
# each loud part: how long it sounds (the 5 ms with sound: an underrun in emulation is a gap, not a lost sample) and what
# tones are in it: 30 kHz and 36 kHz (60 kHz folded) against 1 kHz — the middle one of its windows (0.1 s, twice a second)
czesci, OKNO, BLOK = [], CZEST // 10, CZEST // 200
for a, z in k1dzwiek.dzwieki(s):
    t = [[k1dzwiek.ton(s[i:i + OKNO], hz) for hz in (1000, 30000, 36000)] for i in range(a, z - OKNO, CZEST // 2)]
    gra = sum(max(map(abs, s[i:i + BLOK])) > k1dzwiek.PROG for i in range(a, z, BLOK)) * BLOK / CZEST
    czesci.append([gra] + [sorted(x[k] / max(x[0], 1) for x in t)[len(t) // 2] for k in (1, 2)] + [[x[1] / max(x[0], 1) for x in t]])
nisko = [c for c in czesci if c[1] < 0.01]
wysoko = [c for c in czesci if c[1] > 0.2]
dl_n, dl_w = sum(c[0] for c in nisko), sum(c[0] for c in wysoko)
# QEMU loses some of it, more without KVM: what its codec has not played at an underrun (up to 8 KiB: 43 ms at 48 kHz), and
# whole pieces when the host is late — so at least 21.5 s of the 24 s; that every sample leaves K1 is test_muzyka's to say
wyniki = []


def sprawdz(nazwa, ok, opis):
    wyniki.append(bool(ok))
    print(f"  [{'OK' if ok else 'BŁĄD'}]{'    ' if ok else '  '}{nazwa} — {opis}")


sprawdz("każda część to ton 1 kHz: albo bez 30 kHz, albo z nimi", len(nisko) + len(wysoko) == len(czesci) and nisko and wysoko,
        "; ".join(f"{c[0]:.2f} s" for c in czesci))
sprawdz("głośniki (48 kHz): oba utwory w całości, 30 kHz nie ma", 21.5 <= dl_n <= 25, f"{dl_n:.2f} s")
sprawdz("słuchawki (96 kHz): oba utwory w całości, 30 kHz są", 21.5 <= dl_w <= 25, f"{dl_w:.2f} s")
# The two tracks follow each other without a pause when the computer keeps up (KVM): one loud part, two levels in it — so by the
# windows: 1/2 for most of the first track's 20 s, then 1/4 for most of the second's 4 s, hardly any with another level
okna = [x for c in wysoko for x in c[3]]
pol, cwierc = ([i for i, x in enumerate(okna) if abs(x - ile) < 0.01] for ile in (0.5, 0.25))
sprawdz("30 kHz tak głośne jak w plikach: 1/2 tonu 1 kHz w pierwszym utworze, potem 1/4 w drugim",
        len(pol) >= 34 and len(cwierc) >= 5 and len(okna) - len(pol) - len(cwierc) <= 4 and pol[-1] < cwierc[0],
        f"okna: {len(pol)} z 1/2, {len(cwierc)} z 1/4, innych {len(okna) - len(pol) - len(cwierc)}")
sprawdz("60 kHz nie wraca jako 36 kHz", czesci and max(c[2] for c in czesci) < 0.005, f"{max(c[2] for c in czesci):.5f}")
sys.exit(0 if all(wyniki) else 1)
PY
if [ $r -eq 0 ]; then
    info "muzyka: OK"
else
    echo "[k1] muzyka: BŁĄD — log $TESTY/muzyka.log, plik $WAV"
fi
exit $r
