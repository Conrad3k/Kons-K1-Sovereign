#!/usr/bin/env python3
"""K1 na płycie (ADR 0136): podział partycji K1-EFI na części, które nie są zerami, i sprawdzenie gotowego obrazu ISO.

  plyta.py podziel ESP KATALOG LISTA     KATALOG/a.img (miejsce A do końca obrazów), KATALOG/reszta.img (pozostałe części),
                                         LISTA: wiersze „od dl plik położenie-w-pliku” po kolei według partycji
  plyta.py polozenie LISTA POZ_A POZ_R   „od:poz:dl” każdej części, gdy a.img leży w ISO od bajtu POZ_A, a reszta.img od POZ_R
  plyta.py sprawdz ISO ESP               z opisu płyty (k1_plyta.h) składa partycję i porównuje z ESP, bajt w bajt

Wołane przez scripts/zbuduj-iso.sh. Układ opisu płyty: src/wspolne/k1_plyta.h, pisze go podpisz plyta.
"""
import hashlib
import struct
import sys

UKLAD, MAN = 1024, 1 << 20  # k1_uklad.h: the layout block; the manifest in the slot's last MiB
OPIS, OPIS_BAJTY, CZESCI = 28672, 512, 20
ZIARNO = 65536  # a piece this long is zeros or goes along
PRZERWA = 1 << 20  # shorter zeros between two parts go along: fewer parts


def czytaj(f, od, n):
    f.seek(od)
    b = f.read(n)
    if len(b) != n:
        sys.exit(f"plyta.py: za krótki plik ({f.name}: {od} + {n})")
    return b


def podziel(esp, katalog, lista):
    with open(esp, "rb") as f, open(f"{katalog}/a.img", "wb") as fa, open(f"{katalog}/reszta.img", "wb") as fr:
        f.seek(0, 2)
        rozm = f.tell()
        u = czytaj(f, UKLAD, 48)
        slot, a = struct.unpack_from("<QQ", u, 24)
        man = czytaj(f, a + slot - MAN, 24)
        if u[:4] != b"K1U1" or man[:4] != b"K1M1":
            sys.exit("plyta.py: K1-EFI bez bloku układu albo bez manifestu miejsca A")
        dl_a = struct.unpack_from("<Q", man, 16)[0]
        dl_a = (dl_a + 2047) // 2048 * 2048
        czesci, poz = [], 0
        while poz < rozm:
            if poz == a // ZIARNO * ZIARNO:  # slot A is a part of its own; what stands before it in its first grain is not zeros?
                przed = czytaj(f, poz, a - poz)
                if przed.strip(b"\0"):
                    czesci.append([poz, a - poz])
                czesci.append([a, dl_a])
                koniec = a + dl_a
                poz = (koniec + ZIARNO - 1) // ZIARNO * ZIARNO
                if czytaj(f, koniec, poz - koniec).strip(b"\0"):
                    czesci.append([koniec, poz - koniec])
                continue
            n = min(ZIARNO, rozm - poz)
            if czytaj(f, poz, n).strip(b"\0"):
                if czesci and czesci[-1][0] != a and poz - sum(czesci[-1]) <= PRZERWA:
                    czesci[-1][1] = poz + n - czesci[-1][0]
                else:
                    czesci.append([poz, n])
            poz += n
        if len(czesci) > CZESCI:
            sys.exit(f"plyta.py: K1-EFI ma {len(czesci)} części, opis płyty mieści {CZESCI}")
        with open(lista, "w") as fl:
            for od, dl in czesci:
                cel = fa if od == a else fr
                fl.write(f"{od} {dl} {'a' if od == a else 'r'} {cel.tell()}\n")
                for i in range(0, dl, MAN):
                    cel.write(czytaj(f, od + i, min(MAN, dl - i)))
    print(f"płyta: K1-EFI {rozm >> 20} MiB → {len(czesci)} części, {sum(d for _, d in czesci) >> 20} MiB", file=sys.stderr)


def polozenie(lista, poz_a, poz_r):
    for w in open(lista):
        od, dl, plik, w_pliku = w.split()
        print(f"{od}:{int(poz_a if plik == 'a' else poz_r) + int(w_pliku)}:{dl}")


def sprawdz(iso, esp):
    with open(iso, "rb") as fi, open(esp, "rb") as fe:
        b = czytaj(fi, OPIS, OPIS_BAJTY)
        if b[:4] != b"K1P1" or hashlib.blake2b(b[:496], digest_size=16).digest() != b[496:]:
            sys.exit("plyta.py: brak dobrego opisu płyty w ISO")
        n, rozm = struct.unpack_from("<IQ", b, 4)
        koniec = 0
        for i in range(n + 1):
            od, poz, dl = struct.unpack_from("<QQQ", b, 16 + 24 * i) if i < n else (rozm, 0, 0)
            for x in range(koniec, od, MAN):  # between the parts: zeros
                if czytaj(fe, x, min(MAN, od - x)).strip(b"\0"):
                    sys.exit(f"plyta.py: {x} w K1-EFI nie jest zerem, a nie ma go na płycie")
            for x in range(0, dl, MAN):
                m = min(MAN, dl - x)
                if czytaj(fe, od + x, m) != czytaj(fi, poz + x, m):
                    sys.exit(f"plyta.py: część {i + 1} różni się od K1-EFI (bajt {od + x})")
            koniec = od + dl
    print(f"płyta: K1-EFI z ISO ta sama co na pendrivie ({n} części)", file=sys.stderr)


if __name__ == "__main__":
    if len(sys.argv) == 5 and sys.argv[1] == "podziel":
        podziel(*sys.argv[2:])
    elif len(sys.argv) == 5 and sys.argv[1] == "polozenie":
        polozenie(*sys.argv[2:])
    elif len(sys.argv) == 4 and sys.argv[1] == "sprawdz":
        sprawdz(*sys.argv[2:])
    else:
        sys.exit(__doc__)
