"""K1 — maszyna, z której nic już nie przyjdzie (0.28.5): rozpoznanie i dowody.

1. Proces QEMU zniknął w trakcie (emulacja bez KVM gaśnie czasem po cichu, runner go zabił): log się urywa, a test czekał
   na następny wiersz do końca swojego limitu. Straz mówi to po kilku sekundach.
2. Maszyna stanęła, zanim ruszył K1.

Raz w CI jądro stanęło w 0,7 s startu, przed naszym pierwszym wierszem (docs/PULAPKI.md, „Jądro K1 staje w 0,7 s”).
Zwykły wynik takiego testu to „brak napisu” — nie wiadomo, czy zawiódł K1, czy maszyna. Tutaj: po czym to poznać i co
zapisać, zanim maszyna zgaśnie (stan procesorów z monitora QEMU w <log>.stan).

    python3 -I testy/qemu/k1start.py LOG GNIAZDO    kod 0: stanęła przed K1 (stan zapisany, wypisuje ostatni wiersz)
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

def nasluchuje(gniazdo):
    """Whether a process listens on this unix socket — from /proc/net/unix, without connecting (QEMU's monitor would
    start a session). A listener has the flag __SO_ACCEPTCON (0x10000); a killed process leaves only the file."""
    try:
        for w in open("/proc/net/unix", encoding="utf-8", errors="replace"):
            p = w.split(None, 7)
            if len(p) == 8 and p[7].strip() == gniazdo and int(p[3], 16) & 0x10000:
                return True
    except (OSError, ValueError):
        return True  # nothing to tell by: as before, the test's own limits
    return False


class Straz:
    """Whether the QEMU of a monitor socket is gone: nobody listens there for 5 s after somebody did, or for 60 s from
    the start. Asked anew each time — a test may start the next machine on the same socket."""

    def __init__(self, gniazdo, zegar):
        self.gniazdo, self.zegar = gniazdo, zegar
        self.byl, self.brak_od, self.pytane = False, zegar(), None

    def zniknelo(self):
        t = self.zegar()
        if self.pytane is None or t - self.pytane >= 1:
            self.pytane = t
            if not self.gniazdo or nasluchuje(self.gniazdo):
                self.byl, self.brak_od = True, None
            elif self.brak_od is None:
                self.brak_od = t
        return self.brak_od is not None and t - self.brak_od >= (5 if self.byl else 60)


# Any line of ours: the initramfs' first one comes right after the kernel's own start
NASZ_WIERSZ = re.compile(r"^(?:\[ *\d+\.\d+\] )?K1(?:-[A-Z_]+)?: ", re.M)


def przed_k1(tekst):
    """The kernel's last line when the log holds nothing of K1 (firmware or the kernel only, or no line at all);
    None when K1 has started, or the kernel ended by itself (a panic is a result, not a machine that stands)."""
    if NASZ_WIERSZ.search(tekst) or "Kernel panic" in tekst:
        return None
    wiersze = [w.strip() for w in tekst.splitlines() if w.strip()]
    return wiersze[-1] if wiersze else "(pusty log)"


def zapisz_stan(log, polecenie):
    """The processors' state twice (standing or running in a loop?) into <log>.stan; `polecenie(tekst)` asks QEMU."""
    with open(log + ".stan", "w", encoding="utf-8") as f:
        for p in ("info status", "info registers -a", "info pic", "info registers -a"):
            # the monitor repeats the command letter by letter (its line editing) before the answer: only the answer
            f.write(f"(qemu) {p}\n" + "\n".join(polecenie(p).splitlines()[1:]) + "\n")


if __name__ == "__main__" and len(sys.argv) == 3:
    import k1qemu
    try:
        ostatni = przed_k1(open(sys.argv[1], "rb").read().decode("utf-8", errors="replace"))
    except OSError:
        ostatni = "(brak logu)"
    if ostatni is None:
        sys.exit(1)
    zapisz_stan(sys.argv[1], k1qemu.Maszyna(sys.argv[1], sys.argv[2], "", 60, "").monitor_tekst)
    print(ostatni[:160])
