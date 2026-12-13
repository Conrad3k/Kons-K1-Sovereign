#!/usr/bin/env python3
# Scalanie plików VERSION i CHANGELOG.md dwóch gałęzi (0.22.0 krok 7, ADR 0090 pkt 3):
#
#   python3 -I scripts/scal-galezie.py version PLIK_A PLIK_B WYJSCIE
#       Zapisuje większy numer wersji X.Y.Z z obu plików (wspólny licznik Głównej i Bety).
#
#   python3 -I scripts/scal-galezie.py changelog [--baza PLIK_BAZA] PLIK_A PLIK_B WYJSCIE
#       Łączy wpisy obu gałęzi (Głównej, robota i „BETA”) w kolejności malejących numerów wersji.
#       Wspólne identyczne wpisy zostają raz; różny wpis tej samej wersji nie zmieniony tylko po
#       jednej stronie (albo dwie różne wersje o tym samym numerze) kończy błędem — do rozstrzygnięcia ręcznie.
#
# Używa: scripts/synchronizuj-bete.sh. Test: testy/host/test_synchronizacja.sh.
import re
import sys

WERSJA_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")
NAGLOWEK_RE = re.compile(r"^## \[(\d+\.\d+\.\d+)\][^\n]*\n", re.M)
KONFLIKT_RE = re.compile(r"^(?:<<<<<<<|=======|>>>>>>>)(?: |\n|$)", re.M)


def parsuj_wersje(tekst):
    m = WERSJA_RE.match(tekst.strip())
    if not m:
        raise ValueError(f"zły numer wersji: „{tekst.strip()}”")
    t = tuple(int(x) for x in m.groups())
    if any(x > 255 for x in t):
        raise ValueError(f"numer wersji poza zakresem 0..255: „{tekst.strip()}”")
    return t


def czytaj(sciezka):
    tekst = open(sciezka, encoding="utf-8").read()
    if KONFLIKT_RE.search(tekst):
        raise ValueError(f"{sciezka}: zawiera znaczniki konfliktu git")
    return tekst


def scal_version(a, b, wy):
    wa = parsuj_wersje(czytaj(a))
    wb = parsuj_wersje(czytaj(b))
    w = max(wa, wb)
    open(wy, "w", encoding="utf-8").write(f"{w[0]}.{w[1]}.{w[2]}\n")


def podziel_changelog(tekst, sciezka):
    """Zwraca (wstęp, {krotka_wersji: tekst_wpisu})."""
    m = list(NAGLOWEK_RE.finditer(tekst))
    if not m:
        raise ValueError(f"{sciezka}: brak wpisów wersji (## [X.Y.Z])")
    wstep = tekst[:m[0].start()].rstrip("\n")
    wpisy = {}
    for i, dopas in enumerate(m):
        koniec = m[i + 1].start() if i + 1 < len(m) else len(tekst)
        w = parsuj_wersje(dopas.group(1))
        if w in wpisy:
            raise ValueError(f"{sciezka}: powtórzony wpis wersji {dopas.group(1)}")
        wpisy[w] = tekst[dopas.start():koniec].strip("\n")
    return wstep, wpisy


def scal_wstep(w_baza, w_a, w_b):
    if w_a == w_b:
        return w_a
    if w_baza is not None:
        if w_a == w_baza:
            return w_b
        if w_b == w_baza:
            return w_a
    raise ValueError("nagłówek CHANGELOG.md zmieniony po obu stronach — rozstrzygnij ręcznie")


def scal_changelog(baza, a, b, wy):
    w_baza, e_baza = podziel_changelog(czytaj(baza), baza) if baza else (None, {})
    w_a, e_a = podziel_changelog(czytaj(a), a)
    w_b, e_b = podziel_changelog(czytaj(b), b)
    wstep = scal_wstep(w_baza, w_a, w_b)
    wynik = {}
    for w in set(e_a) | set(e_b):
        sa, sb = e_a.get(w), e_b.get(w)
        if sa is not None and sb is not None:
            if sa == sb:
                wynik[w] = sa
            elif baza and w in e_baza and sa == e_baza[w]:
                wynik[w] = sb
            elif baza and w in e_baza and sb == e_baza[w]:
                wynik[w] = sa
            else:
                v = ".".join(map(str, w))
                raise ValueError(f"CHANGELOG.md: różne wpisy tej samej wersji {v} — rozstrzygnij ręcznie")
        elif sa is not None:
            if baza and w in e_baza:
                v = ".".join(map(str, w))
                raise ValueError(f"CHANGELOG.md: wpis {v} usunięty po jednej stronie — rozstrzygnij ręcznie")
            wynik[w] = sa
        else:
            if baza and w in e_baza:
                v = ".".join(map(str, w))
                raise ValueError(f"CHANGELOG.md: wpis {v} usunięty po jednej stronie — rozstrzygnij ręcznie")
            wynik[w] = sb
    posortowane = [wynik[w] for w in sorted(wynik, reverse=True)]
    calosc = wstep + "\n\n" + "\n\n".join(posortowane) + "\n"
    open(wy, "w", encoding="utf-8").write(calosc)


def main(args):
    try:
        if len(args) == 4 and args[0] == "version":
            scal_version(args[1], args[2], args[3])
            return 0
        if len(args) >= 4 and args[0] == "changelog":
            baza = None
            reszta = args[1:]
            if len(reszta) == 5 and reszta[0] == "--baza":
                baza, reszta = reszta[1], reszta[2:]
            if len(reszta) == 3:
                scal_changelog(baza, reszta[0], reszta[1], reszta[2])
                return 0
        print("użycie: scal-galezie.py version A B WY | changelog [--baza BAZA] A B WY", file=sys.stderr)
        return 2
    except (OSError, ValueError) as e:
        print(f"scal-galezie: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
