"""K1 — nazwy elementów ekranu po angielsku (0.28.0, ADR 0100). Test pisze nazwy po polsku; opis ekranu ma przy przyciskach
i ikonach ich napis, więc po zmianie języka K1 — angielski. Tu tabela polski → angielskie (jezyki/angielski/*.txt, ta sama,
z której robi się K1): Maszyna.element() szuka obu nazw. Tylko biblioteka standardowa."""
import os
import re

KATALOG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "jezyki", "angielski")
WPIS = re.compile(r'("(?:[^"\\]|\\.)*")\s*(?:\[[^\]]+\])?\s*=\s*("(?:[^"\\]|\\.)*")')


def _tekst(c):
    return re.sub(r'\\(.)', lambda m: {"n": "\n"}.get(m.group(1), m.group(1)), c[1:-1])


def tabela():
    """{Polish text: the set of its English ones (one for each context)}."""
    wynik = {}
    for p in sorted(os.listdir(KATALOG)):
        if p.endswith(".txt"):
            with open(os.path.join(KATALOG, p), encoding="utf-8") as f:
                wiersze = "".join(l for l in f if not l.startswith("#"))
            for m in WPIS.finditer(wiersze):
                wynik.setdefault(_tekst(m.group(1)), set()).add(_tekst(m.group(2)))
    return wynik
