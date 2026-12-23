"""Harness testów QEMU (testy/qemu/k1qemu.py, k1start.py) na hoście, bez QEMU: maszyna to skrypt, zegar jest udawany.

Test, który niczego nie sprawdził, nie może być zielony, a jeden zgubiony klik nie może psuć następnych kroków:
  1. klik — przycisk zawsze wraca na górę: gdy ekran potwierdza, gdy wstrzymuje wiersz kursora (okno rysuje cały czas)
     i gdy nie odpowiada nic;
     Długa droga kursora na wolnej maszynie: bez poprawek w trakcie;
  2. klik_w — brak elementu, okna albo elementu dostępnego to niezaliczone sprawdzenie z listą tego, co jest;
     wyciszony=True klika wyciszony element i nie przyjmuje zwykłego; element, który przesunął się w drodze kursora
     (pasek środkuje się, gdy dochodzi okno), dostaje klik tam, gdzie stoi;
  3. maszyna, która stoi przed pierwszym wierszem K1: rozpoznana, stan procesorów zapisany raz; K1 już ruszył albo jądro
     samo skończyło paniką — to nie jest taka maszyna;
  4. QEMU, które zniknęło w trakcie: czekanie kończy się po kilku sekundach, z jedną uwagą; NEGATYWNE: żywe QEMU, QEMU
     jeszcze startujące i następna maszyna na tym samym gnieździe — czekanie trwa jak zawsze;
  5. program K1, który padł (wiersz jądra: zły adres, _FORTIFY_SOURCE), oblewa test, choć wszystko inne przeszło — także
     w innej maszynie tego testu i z wierszem jądra w środku naszego; NEGATYWNE: awaria celowa programu testowego i program
     strefy (jego jądro to nie K1).
Użycie: python3 -I testy/host/test_harness.py (Makefile: host-test_harness).
"""
import contextlib
import io
import os
import re
import socket
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "qemu"))
import k1qemu  # noqa: E402
import k1start  # noqa: E402

bledy = []
ile = 0


def spr(nazwa, warunek, opis=""):
    global ile
    ile += 1
    if not warunek:
        bledy.append(nazwa)
        print(f"test_harness: BŁĄD: {nazwa} {opis}")


class Zegar:
    """time.time and time.sleep of the harness: no real waiting."""
    teraz = 1000.0

    def time(self):
        return self.teraz

    def sleep(self, s):
        self.teraz += s


class Udawana(k1qemu.Maszyna):
    """A machine whose screen answers the monitor's commands as ekran does: `kursor` — writes its cursor line,
    `opis` — a new description after a press; both off — a machine that answers nothing."""

    def __init__(self, log, kursor=True, opis=False):
        super().__init__(log, "", "", 600, "t")
        self.log_, self.polecenia, self.xy, self.wcisniety = "", [], [100, 100], False
        self.pisze_kursor, self.pisze_opis, self.nr = kursor, opis, 1
        self.kolejka, self.powolna, self.potem, self.kliki = [], False, None, []
        self.wiersz()

    def tekst(self):
        return self.log_

    def wiersz(self):
        self.log_ += (f"K1-EKRAN: kursor {self.xy[0]},{self.xy[1]} przycisk "
                      f"{'wciśnięty' if self.wcisniety else 'puszczony'} (zdarzenia)\n")

    def ekran_opis(self, rekordy):
        self.nr += 1
        self.log_ += f"K1-TEST: ekran {self.nr} 1/1: {rekordy}\n"

    def monitor(self, *polecenia):
        for p in polecenia:
            self.polecenia.append(p)
            if p.startswith("mouse_move"):
                self.kolejka.append((int(p.split()[1]), int(p.split()[2])))
                if self.powolna and len(self.kolejka) > 1 and p != "mouse_move 0 0":
                    continue  # QEMU's queue on a slow machine: one move gets through at a time, the rest with later events
                for dx, dy in self.kolejka[:1] if self.powolna else self.kolejka:
                    self.xy = [self.xy[0] + dx, self.xy[1] + dy]
                self.kolejka = self.kolejka[1:] if self.powolna else []
                self.wiersz()  # the pointer's way is always seen: these cases are about the button
                if self.potem:
                    self.ekran_opis(self.potem)
                    self.potem = None
            elif p.startswith("mouse_button"):
                self.wcisniety = p.split()[1] != "0"
                if self.wcisniety:
                    self.kliki.append(list(self.xy))
                if self.pisze_kursor:
                    self.wiersz()
                if self.pisze_opis and self.wcisniety:
                    self.ekran_opis(EKRAN)

    def monitor_tekst(self, polecenie):
        return f"i\x1b[K{polecenie}\n<{polecenie}>\n(qemu) "


EKRAN = ("P 0 0,0,1280,800 0 Pulpit | O 4 200,100,700,500 1 Ustawienia | B 4 300,200,100,20 0 Mikrofon 2 | "
         "B 4 300,240,100,20 2 Szybka grafika 3 | Z 4 210,300,100,30 0 Wygląd")
zegar = k1qemu.time = Zegar()


def cicho(f, *a, **kw):
    """(the result, what it printed)"""
    b = io.StringIO()
    with contextlib.redirect_stdout(b):
        w = f(*a, **kw)
    return w, b.getvalue()


with tempfile.TemporaryDirectory() as d:
    log = os.path.join(d, "t.log")
    # 1. the button goes up whatever the screen says; how long an unanswered click takes
    for nazwa, kursor, opis, najwyzej, uwaga in (("ekran potwierdza", True, False, 1, False),
                                                 ("okno rysuje cały czas: tylko opis", False, True, 4, False),
                                                 ("nikt nie odpowiada", False, False, 13, True)):
        q = Udawana(log, kursor, opis)
        q.ekran_opis(EKRAN)
        od = zegar.teraz
        w, wyszlo = cicho(q.klik, 350, 210)
        guziki = [p for p in q.polecenia if p.startswith("mouse_button")]
        spr(f"klik, {nazwa}: wciśnięty i puszczony", w and guziki == ["mouse_button 1", "mouse_button 0"], str(guziki))
        spr(f"klik, {nazwa}: czas", zegar.teraz - od <= najwyzej, f"{zegar.teraz - od:.1f} s")
        spr(f"klik, {nazwa}: uwaga", ("[uwaga]" in wyszlo) == uwaga, wyszlo)

    # the pointer on a slow machine: the rest of a long way comes with the moves of no length, no correction on top of it
    q = Udawana(log)
    q.powolna = True
    w, _ = cicho(q.idz, 700, 100)
    spr("idz: wolna maszyna, cel bez poprawek", w and q.xy == [700, 100] and
        sum(p == "mouse_move 100 0" for p in q.polecenia) == 6 and
        all(p in ("mouse_move 100 0", "mouse_move 0 0") for p in q.polecenia), str(q.polecenia))

    # 2. klik_w: an element that is there; each reason not to click is a failed check, and nothing is clicked
    q = Udawana(log)
    q.ekran_opis(EKRAN)
    e, _ = cicho(q.klik_w, "Ustawienia", "Mikrofon 2", "przycisk")
    spr("klik_w: element jest", e and e["nazwa"] == "Mikrofon 2" and q.wyniki == [] and q.xy == [350, 210], str(q.xy))
    e, _ = cicho(q.klik_w, "Ustawienia", "Szybka grafika 3", "przycisk", wyciszony=True)
    spr("klik_w: wyciszony kliknięty na życzenie", e and q.wyniki == [] and q.xy == [350, 250], str(q.xy))
    q = Udawana(log)
    q.ekran_opis(EKRAN)
    q.potem = EKRAN.replace("300,200,100,20 0 Mikrofon 2", "260,200,100,20 0 Mikrofon 2")  # moves under the pointer's way
    e, _ = cicho(q.klik_w, "Ustawienia", "Mikrofon 2", "przycisk")
    spr("klik_w: element przesunął się po drodze — kliknięty tam, gdzie stoi", e and q.xy == [310, 210] and
        q.kliki == [[310, 210]], str((q.xy, q.kliki)))
    for nazwa, okno, element, rodzaj, wyc, wzor in (
            ("nie ma elementu", "Ustawienia", "Mikrofon 9", "przycisk", False, r"nie ma takiego elementu; są: Mikrofon 2, "),
            ("nie ma okna", "Zegar", "Zamknij", None, False, r"nie ma okna „Zegar”; są: Pulpit, Ustawienia"),
            ("inny rodzaj", "Ustawienia", "Wygląd", "przycisk", False, r"to zakladka, nie przycisk"),
            ("wyciszony bez pytania", "Ustawienia", "Szybka grafika 3", "przycisk", False, r"element jest wyciszony"),
            ("zwykły zamiast wyciszonego", "Ustawienia", "Mikrofon 2", "przycisk", True, r"element nie jest wyciszony")):
        q = Udawana(log)
        q.ekran_opis(EKRAN)
        e, wyszlo = cicho(q.klik_w, okno, element, rodzaj, wyciszony=wyc)
        spr(f"klik_w NEGATYWNE, {nazwa}: niezaliczone, bez kliknięcia", e is None and q.wyniki == [False] and
            q.polecenia == [], str((q.wyniki, q.polecenia)))
        spr(f"klik_w NEGATYWNE, {nazwa}: powód", re.search(wzor, wyszlo), wyszlo)

    # 3. a machine that stands before K1
    JADRO = "[    0.10] Linux version 7\n[    0.67] PCI: Using ACPI for IRQ routing\n"
    for nazwa, tekst, stoi in (("jądro stoi", JADRO, "[    0.67] PCI: Using ACPI for IRQ routing"),
                               ("pusty log", "", "(pusty log)"),
                               ("K1 ruszył", JADRO + "K1-INITRAMFS: start\n", None),
                               ("K1 ruszył, wiersz z czasem jądra", JADRO + "[    0.90] K1: Powod (1): x\n", None),
                               ("panika jądra", JADRO + "[    0.80] Kernel panic - not syncing: x\n", None)):
        spr(f"przed_k1: {nazwa}", k1start.przed_k1(tekst) == stoi, repr(k1start.przed_k1(tekst)))
    q = Udawana(log)
    q.log_ = JADRO
    _, wyszlo = cicho(lambda: [q.sprawdz("pulpit", False), q.sprawdz("drugi", False)])
    stan = open(log + ".stan", encoding="utf-8").read()
    spr("stan maszyny: raz, z procesorami", wyszlo.count("K1 w ogóle nie ruszył") == 1 and
        stan.count("info registers -a>") == 2, wyszlo)

    # a line left out by nadzorca's limit of the log
    open(log, "w").write("K1-NADZORCA: start\nK1-NADZORCA: pominięto 4 wierszy logu usługi strefa-6 (limit)\n")
    q = k1qemu.Maszyna(log, "/nie/ma", d, 10000, "t")
    _, wyszlo = cicho(lambda: [q.sprawdz("okno", False), q.sprawdz("drugie", False)])
    spr("wiersze pominięte przez nadzorcę: uwaga raz, z usługą", wyszlo.count("brakujący mógł być wśród nich: strefa-6 4") == 1,
        wyszlo)
    _, wyszlo = cicho(q.sprawdz, "okno", True)
    spr("sprawdzenie zaliczone: bez uwagi", "[uwaga]" not in wyszlo, wyszlo)

    # 4. QEMU gone: a real listening socket, closed as by a killed process (its file stays)
    gn = os.path.join(d, "m.sock")

    def nasluch():
        with contextlib.suppress(OSError):
            os.unlink(gn)
        s = socket.socket(socket.AF_UNIX)
        s.bind(gn)
        s.listen(1)
        return s

    def ile_czekal(q):
        od = zegar.teraz
        w, wyszlo = cicho(q.czekaj, "czego nie będzie", czas=100)
        return w, zegar.teraz - od, wyszlo.count("proces QEMU zniknął")
    open(log, "w").close()
    s = nasluch()
    q = k1qemu.Maszyna(log, gn, d, 10000, "t")
    w, t, u = ile_czekal(q)
    spr("żywe QEMU: czeka do końca czasu", w is None and t >= 100 and u == 0, f"{t:.0f} s, uwag {u}")
    s.close()
    w, t, u = ile_czekal(q)
    spr("QEMU zniknęło: czekanie kończy się samo, uwaga", w is None and 5 <= t <= 8 and u == 1, f"{t:.0f} s, uwag {u}")
    od = zegar.teraz
    w, wyszlo = cicho(q.czekaj_na, lambda: False, 100)
    spr("następne czekanie: od razu, uwaga tylko raz", w is False and zegar.teraz - od <= 1 and not wyszlo, wyszlo)
    s = nasluch()
    zegar.sleep(2)
    w, t, u = ile_czekal(q)
    spr("następna maszyna na tym samym gnieździe: czeka znowu", t >= 100 and u == 0, f"{t:.0f} s, uwag {u}")
    s.close()
    os.unlink(gn)
    q = k1qemu.Maszyna(log, gn, d, 10000, "t")
    zegar.sleep(20)
    spr("QEMU jeszcze startuje: nie zniknęło", not q.straz.zniknelo())
    zegar.sleep(50)
    spr("QEMU nie ruszyło w ogóle", q.straz.zniknelo())
    open(log, "w").write("reboot: Power down\n")
    s = nasluch()
    q = k1qemu.Maszyna(log, gn, d, 10000, "t")
    q.straz.zniknelo()
    s.close()
    w, t, u = ile_czekal(q)
    spr("K1 wyłączył maszynę: koniec czekania bez uwagi", w is None and t <= 8 and u == 0, f"{t:.0f} s, uwag {u}")

# 5. a program of K1 that fell
SEGV = "[  132.036662] gui[80]: segfault at 54 ip 00007f56e9bdfcb5 sp 00007fff5b44f5a0 error 4 in gui[16cb5]\n"
CELOWA = "[    2.333786] traps: test-systemu[91] trap invalid opcode ip:7f91f868304c sp:7fffe29cc560 error:0\n"
STREFA = "K1-STREFA: gość: probny[31]: segfault at 0 ip 0 sp 0 error 4\n"


def konczy(*logi):  # the exit code of a test that passed its one check, with these logs of its machines
    k1qemu.Maszyna.logi = []
    with tempfile.TemporaryDirectory() as d:
        for nr, tresc in enumerate(logi):
            open(f"{d}/{nr}.log", "w", encoding="utf-8").write(tresc)
            q = k1qemu.Maszyna(f"{d}/{nr}.log", f"{d}/brak.sock", d, 60, "test")
        q.wyniki.append(True)
        with contextlib.redirect_stdout(io.StringIO()):
            try:
                q.koniec(wylacz=False)
            except SystemExit as e:
                return e.code


spr("bez awarii: test zaliczony", konczy("K1-GUI: pulpit gotowy\n") == 0)
spr("pulpit padł: test oblany, choć wszystko inne przeszło", konczy("K1-GUI: a\n" + SEGV + "K1-GUI: pulpit gotowy\n") == 1)
spr("wiersz jądra w środku naszego", konczy("K1-NADZORCA: gui zako" + SEGV + "ńczony sygnałem 11\n") == 1)
spr("_FORTIFY_SOURCE w programie K1", konczy(CELOWA.replace("test-systemu", "nadzorca")) == 1)
spr("awaria w innej maszynie tego testu", konczy(SEGV, "K1-GUI: pulpit gotowy\n") == 1)
spr("NEGATYWNE: celowa awaria programu testowego, program strefy", konczy(CELOWA + STREFA) == 0)

print(f"test_harness: {ile} sprawdzeń, {len(bledy)} błędów")
sys.exit(1 if bledy else 0)
