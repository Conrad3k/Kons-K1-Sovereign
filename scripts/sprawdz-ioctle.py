#!/usr/bin/env python3
"""K1 — listy ioctl karty graficznej zgodne z programami (0.26.0, ADR 0097).

Klatki programów `ekran`, `filmy` i `posrednik` wpuszczają tylko numery z src/nadzorca/ioctle_karty.h. Numer, którego
tam brakuje, kończy program kodem 159 dopiero na prawdziwej karcie, a w QEMU karty nie ma. Dlatego przy każdej budowie
ten skrypt wyciąga z gotowych programów (objdump) wszystkie stałe wyglądające jak ioctl karty i porównuje je z listami:
numer w programie spoza listy albo numer na liście, którego program nie ma, to błąd.

Użycie: sprawdz-ioctle.py WYPISZ KATALOG_PROGRAMOW   (WYPISZ: build/obj/wypisz_ioctle)"""

import os
import re
import subprocess
import sys

# Numbers a program has in its code and never sends: libdrm's functions behind a table of pointers, which the linker
# cannot drop. Nothing K1 asks of i965 leads to them, and a render node refuses them.
NIEUZYWANE = {"filmy": {0x80046402: "GET_MAGIC", 0x40046411: "AUTH_MAGIC", 0xC008640A: "GEM_FLINK", 0xC010640B: "GEM_OPEN",
                        0xC0186455: "I915_GEM_PIN", 0x40086456: "I915_GEM_UNPIN", 0xC0086465: "I915_GET_PIPE_FROM_CRTC_ID"}}


def z_programu(plik):
    """The constants in the program's code that are an ioctl of type 'd' (DRM) or DMA_BUF_IOCTL_SYNC."""
    kod = subprocess.run(["objdump", "-d", "--no-show-raw-insn", plik], check=True, capture_output=True, text=True).stdout
    liczby = {int(m, 16) & 0xFFFFFFFF for m in re.findall(r"\$0x([0-9a-f]{8,16})\b", kod)}
    return {n for n in liczby if n == 0x40086200 or
            ((n >> 8) & 0xFF == ord("d") and n >> 30 and 0 < (n >> 16) & 0x3FFF < 4096)}


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    listy = {}
    for w in subprocess.run([sys.argv[1]], check=True, capture_output=True, text=True).stdout.split("\n"):
        if w:
            program, numer = w.split()
            listy.setdefault(program, set()).add(int(numer, 16))
    wspolne = listy.pop("wspolne")
    bledy = 0
    for program, lista in sorted(listy.items()):
        ma = z_programu(os.path.join(sys.argv[2], program))
        pomin = set(NIEUZYWANE.get(program, {}))
        for n in sorted(ma - lista - pomin - wspolne):
            print(f"  {program}: ioctl {n:#010x} jest w programie, a nie ma go w src/nadzorca/ioctle_karty.h")
            bledy += 1
        for n in sorted((lista - ma - wspolne) | (pomin - ma) | (pomin & lista)):
            print(f"  {program}: ioctl {n:#010x} jest na liście, a program go nie ma (usuń go z listy)")
            bledy += 1
        if not bledy:
            print(f"  {program}: OK ({len(lista)} ioctl karty na liście klatki)")
    if bledy:
        sys.exit("[k1] BŁĄD: listy ioctl karty niezgodne z programami")


if __name__ == "__main__":
    main()
