#!/usr/bin/env python3
"""K1 — tabela plików od producentów dla wzmacniaczy głośników laptopów (ADR 0138): jadro/pliki-wzmacniaczy.txt.

Wzmacniacz (Cirrus CS35L41, CS35L54/56/57, Texas Instruments TAS2781) dostaje od sterownika program i ustawienia głośników
tego jednego modelu laptopa: nazwa pliku ma w sobie numer modelu (PCI subsystem). W linux-firmware jest ich kilkaset, a większość
nazw to odnośniki z pliku WHENCE do wspólnego pliku. Ten skrypt czyta rozpakowane wydanie linux-firmware i pisze tabelę od
nowa — po zmianie K1_PLIKI_KART_WERSJA w jadro/wersja.env:

    curl -fsSL https://cdn.kernel.org/pub/linux/kernel/firmware/linux-firmware-<wersja>.tar.xz | tar -xJ -C <katalog> --strip-components=1
    python3 -I scripts/pliki-wzmacniaczy.py <katalog>
"""
import hashlib
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABELA = os.path.join(REPO, "jadro", "pliki-wzmacniaczy.txt")
# the names the drivers ask for (sound/hda/codecs/side-codecs/*.c)
NAZWY = re.compile(r"(cirrus/cs35l(41-dsp1-spk-(prot|cali)|5[467]-[ab]\d-dsp1-misc)[-\w.]*\.(wmfw|bin)"
                   r"|(TAS2XXX|TIAS2781|INT8866|TXNW2781)\w*\.bin)$")
GLOWA = """# Pliki od producentów wzmacniaczy głośników w laptopach (ADR 0138) — tabela jak jadro/oprogramowanie-kart.txt, ale pisze ją
# scripts/pliki-wzmacniaczy.py z wydania linux-firmware (wersja: jadro/wersja.env). Nie zmieniaj ręcznie.
# Kolumny: nazwa, o którą prosi sterownik | ścieżka w linux-firmware | SHA-256.
"""


def spis(whence):
    """Names of the release: {name: path of the real file}."""
    pliki, linki = {}, {}
    for w in open(whence, encoding="utf-8", errors="replace"):
        m = re.match(r'(?:File|RawFile): *"?([^"\n]+?)"? *$', w)
        if m:
            pliki[m.group(1)] = m.group(1)
        m = re.match(r'Link: *"?([^"\n]+?)"? *-> *"?([^"\n]+?)"? *$', w)
        if m:
            linki[m.group(1)] = os.path.normpath(os.path.join(os.path.dirname(m.group(1)), m.group(2)))
    for nazwa, cel in linki.items():
        for _ in range(4):
            cel = linki.get(cel, cel)
        pliki[nazwa] = cel
    return pliki


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    kat = sys.argv[1]
    wiersze = []
    for nazwa, cel in sorted(spis(os.path.join(kat, "WHENCE")).items()):
        if NAZWY.match(nazwa):
            with open(os.path.join(kat, cel), "rb") as f:
                wiersze.append(f"{nazwa} {cel} {hashlib.sha256(f.read()).hexdigest()}\n")
    with open(TABELA, "w", encoding="utf-8") as f:
        f.write(GLOWA)
        f.writelines(wiersze)
    print(f"[k1] {os.path.relpath(TABELA, REPO)}: {len(wiersze)} plików")


if __name__ == "__main__":
    main()
