"""K1 — maszyna, która stanęła, zanim ruszył K1 (0.28.5): rozpoznanie i dowody.

Raz w CI jądro stanęło w 0,7 s startu, przed naszym pierwszym wierszem (docs/PULAPKI.md, „Jądro K1 staje w 0,7 s”).
Zwykły wynik takiego testu to „brak napisu” — nie wiadomo, czy zawiódł K1, czy maszyna. Tutaj: po czym to poznać i co
zapisać, zanim maszyna zgaśnie (stan procesorów z monitora QEMU w <log>.stan).

    python3 -I testy/qemu/k1start.py LOG GNIAZDO    kod 0: stanęła przed K1 (stan zapisany, wypisuje ostatni wiersz)
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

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
