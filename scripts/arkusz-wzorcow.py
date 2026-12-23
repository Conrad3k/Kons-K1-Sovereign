#!/usr/bin/env python3
"""Zrzuty wzorcowe do oceny właściciela (0.28.5, decyzja D3): wszystkie okna, które wyglądają inaczej niż wzorzec, na jednym
obrazie — w wierszu kolejno: przed (wzorzec), po (teraz), różnica (inne piksele na czerwono). Okno bez wzorca (nowe): samo
„po”. Bierze build/testy/wzorce/ po test-wzorce.sh (albo test-aktualizacja-siec.sh) i wypisuje nazwy wierszy od góry.

Użycie: python3 -I scripts/arkusz-wzorcow.py [KATALOG] [OBRAZ.png]     kod 1: nic się nie różni
Potem: obraz do właściciela, po jego „OK” scripts/przyjmij-wzorce.sh.
"""
import os
import sys

REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(REPO, "testy", "qemu"))
import k1wzorce  # noqa: E402

TLO, ODSTEP = b"\xe8\xe4\xdc", 16


def main(katalog, cel):
    nazwy = sorted(f[:-len("-po.png")] for f in os.listdir(katalog) if f.endswith("-po.png")) if os.path.isdir(katalog) else []
    if not nazwy:
        print(f"[k1] nic się nie różni od wzorców ({katalog})")
        return 1
    wiersze = [[o for o in (k1wzorce.wczytaj(os.path.join(katalog, f"{n}-{c}.png")) for c in ("przed", "po", "roznica")) if o]
               for n in nazwy]
    szer = max(sum(o[0] + ODSTEP for o in w) for w in wiersze) + ODSTEP
    pusty = TLO * szer
    obraz, wys = [pusty] * ODSTEP, ODSTEP
    for obrazy in wiersze:
        h = max(o[1] for o in obrazy)
        for y in range(h):
            linia = TLO * ODSTEP + b"".join((o[2][y * o[0] * 3:(y + 1) * o[0] * 3] if y < o[1] else TLO * o[0]) + TLO * ODSTEP
                                            for o in obrazy)
            obraz.append(linia + pusty[len(linia):])
        obraz += [pusty] * ODSTEP
        wys += h + ODSTEP
    k1wzorce.zapisz(cel, szer, wys, b"".join(obraz))
    print(f"[k1] do oceny ({len(nazwy)}): {cel}")
    for i, (n, w) in enumerate(zip(nazwy, wiersze), 1):
        print(f"  {i}. {n}" + ("" if len(w) > 1 else " — nowe okno, bez wzorca"))
    return 0


if __name__ == "__main__":
    k = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "build", "testy", "wzorce")
    sys.exit(main(k, sys.argv[2] if len(sys.argv) > 2 else os.path.join(k, "arkusz.png")))
