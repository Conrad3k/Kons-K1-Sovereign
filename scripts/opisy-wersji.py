#!/usr/bin/env python3
# Opisy wersji do ogłoszenia wydania (0.10.5 krok 2, ADR 0046, decyzja D13, zasady T18) — z CHANGELOG.md:
#
#   python3 -I scripts/opisy-wersji.py CHANGELOG.md WERSJA            → wiersze „wersja<TAB>opis<TAB>tekst” albo
#                                                                       „wersja<TAB>poprawki” (od najnowszej, do 8)
#   python3 -I scripts/opisy-wersji.py --nowa-linia CHANGELOG.md WERSJA → kod 0, gdy wpis WERSJI ma znacznik nowej
#                                                                       linii jądra
#   python3 -I scripts/opisy-wersji.py --sprawdz CHANGELOG.md          → kod 0, gdy każdy wpis od 0.10.5 ma opis,
#                                                                       a od 0.30.0 zaczyna się po angielsku (decyzja właściciela 2026-12-25)
#   python3 -I scripts/opisy-wersji.py --galaz glowna|beta CHANGELOG.md WERSJA → jak pierwsze, dla ogłoszenia tej
#                                                                       gałęzi (domyślnie glowna)
#
# 0.22.0 krok 6 (ADR 0090): wpis wydania Beta ma nagłówek „## [0.22.3] BETA — <data>”. Ogłoszenie Głównej opisuje tylko
# wpisy Głównej (to, co z Bety przeszło do Głównej, opisuje wpis zbiorczy przeniesienia) — laptop na Głównej nie
# czyta o zmianach, których nie dostanie; ogłoszenie Bety opisuje wszystkie (Beta zawiera całą Główną).
#
# Wpis wersji od ludzi ma wiersz „Opis w K1: …” (jeden akapit prostym językiem, bez numerów kroków i ADR; może iść
# w kilku wierszach — do pustego wiersza). Wpis robota (krok 3) zamiast niego ma znacznik `<!-- k1: poprawki -->` —
# K1 pokazuje wtedy swoje stałe zdanie. Znacznik `<!-- k1: nowa linia jądra -->` dodaje dopisek w pytaniu o instalację.
# Tekst sprawdza jeszcze narzędzie podpisu (narzedzia/wydanie.c) tą samą funkcją co K1.
import re, sys

OD = (0, 10, 5)  # wcześniejsze wpisy nie mają opisu w K1
OD_ANG = (0, 30, 0)  # od tej wersji wpis zaczyna się od angielskiego opisu, polski jest pod nagłówkiem PO_POLSKU
PO_POLSKU = "### Po polsku"
MAKS = 8


def wersja(t):
    return tuple(int(x) for x in t.split("."))


def wpisy(sciezka):
    """[(wersja, tekst wpisu, czy wpis Bety)] od najnowszego."""
    tekst = open(sciezka, encoding="utf-8").read()
    czesci = re.split(r"^## \[(\d+\.\d+\.\d+)\]([^\n]*)\n", tekst, flags=re.M)
    return [(wersja(czesci[i]), czesci[i + 2], beta(czesci[i + 1])) for i in range(1, len(czesci) - 2, 3)]


def beta(naglowek):
    """Reszta nagłówka po „## [X.Y.Z]” — wpis Bety: „ BETA — <data>”."""
    return re.match(r"\s+BETA\b", naglowek) is not None


def opis(tresc):
    """('opis', tekst) | ('poprawki', None) | None."""
    if "<!-- k1: poprawki -->" in tresc:
        return ("poprawki", None)
    m = re.search(r"^Opis w K1:[ \t]*(.*?)(?:\n[ \t]*\n|\Z)", tresc, flags=re.M | re.S)
    if m is None:
        return None
    return ("opis", " ".join(m.group(1).split()))


def angielski_zly(tresc):
    """Why the entry does not begin with its English part (decyzja właściciela 2026-12-25), or None."""
    czesci = re.split(rf"^{PO_POLSKU}[ \t]*$", tresc, flags=re.M)
    if len(czesci) != 2:
        return f"bez jednego nagłówka „{PO_POLSKU}” między opisem angielskim a polskim"
    if not re.search(r"[A-Za-z]{2}", czesci[0]):
        return f"bez angielskiego opisu nad „{PO_POLSKU}”"
    if re.search("[ąćęłńśźżĄĆĘŁŃŚŹŻ]", re.sub(r"`[^`\n]*`|„[^”\n]*”", "", czesci[0])):
        return f"polski tekst nad „{PO_POLSKU}” (najpierw angielski)"
    return None if re.search(r"\w{2}", czesci[1]) else f"bez polskiego opisu pod „{PO_POLSKU}”"


# The characters K1 can show in a description (k1_ogl_tekst_dobry, src/wspolne/k1_ogloszenie.c: ZNAKI and the ASCII
# letters and digits) — the release build refuses any other (0.23.0: "→" stopped the build of Beta)
ZNAKI = set(" .,:;!?()-\"'/%+ĄąĆćĘęŁłŃńÓóŚśŹźŻż·–—…„”")
TEKST_MAKS = 400


def tekst_zly(tekst):
    """Why the build would refuse the description (T18), or None."""
    zle = sorted({z for z in tekst if not (z.isascii() and z.isalnum()) and z not in ZNAKI})
    if zle:
        return "znaki spoza tabeli K1: " + " ".join(zle)
    if len(tekst.encode()) > TEKST_MAKS:
        return f"dłuższy niż {TEKST_MAKS} bajtów"
    if "://" in tekst or "www." in tekst:
        return "adres"
    return None


def main(a):
    if len(a) == 2 and a[0] == "--sprawdz":
        zle = []
        for w, t, _ in wpisy(a[1]):
            o = opis(t) if w >= OD else ("poprawki", None)
            if o is None:
                zle.append(f"CHANGELOG.md: wpis {'.'.join(map(str, w))} bez „Opis w K1:” (ani znacznika robota)")
            elif o[0] == "opis" and tekst_zly(o[1]):
                zle.append(f"CHANGELOG.md: wpis {'.'.join(map(str, w))}: „Opis w K1:” — {tekst_zly(o[1])}")
            if w >= OD_ANG and angielski_zly(t):
                zle.append(f"CHANGELOG.md: wpis {'.'.join(map(str, w))} {angielski_zly(t)}")
        for z in zle:
            print(z)
        return 1 if zle else 0
    if len(a) == 3 and a[0] == "--nowa-linia":
        for w, t, _ in wpisy(a[1]):
            if w == wersja(a[2]):
                return 0 if "<!-- k1: nowa linia jądra -->" in t else 1
        return 1
    galaz = "glowna"
    if len(a) == 4 and a[0] == "--galaz" and a[1] in ("glowna", "beta"):
        galaz, a = a[1], a[2:]
    if len(a) != 2:
        print(__doc__ or "użycie: opisy-wersji.py CHANGELOG WERSJA", file=sys.stderr)
        return 2
    n = 0
    for w, t, b in wpisy(a[0]):
        if w > wersja(a[1]) or (b and galaz == "glowna"):
            continue
        if w < OD or n == MAKS:
            break
        o = opis(t)
        if o is None:
            print(f"opisy-wersji: wpis {'.'.join(map(str, w))} bez „Opis w K1:”", file=sys.stderr)
            return 1
        print(".".join(map(str, w)) + ("\tpoprawki" if o[0] == "poprawki" else "\topis\t" + o[1]))
        n += 1
    return 0


sys.exit(main(sys.argv[1:]))
