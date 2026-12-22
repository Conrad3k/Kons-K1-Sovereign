#!/usr/bin/env python3
# Aplikacje ze Sklepu z warstwą do zbudowania (0.14.0 krok 3, ADR 0070): wiersze K1_STREFY (src/wspolne/k1_uslugi.h —
# jedyna lista) z kolumną `zrodlo` = SKLEP, których warstwa ma tabelę pakietów strefy/<obraz>.txt (aplikacja próbna
# obrazu testowego jej nie ma). Wypisuje „<numer strefy> <obraz>” po jednej w wierszu, rosnąco.
# 0.28.0 (ADR 0103): aplikacja z osobną wersją angielską ma drugą tabelę, strefy/<obraz>-en.txt. „--warstwy” wypisuje same
# nazwy warstw do zbudowania: <obraz>, a z drugą tabelą też <obraz>-en (nazwa obrazu w K1_STREFY nigdy nie kończy się na -en).
# Używają: scripts/zbuduj-strefe.sh i zbuduj-aplikacje.sh (warstwy), wersje-aplikacji.py (strefy/sklep.txt),
# katalog-sklepu.py (katalog Sklepu w wydaniu k1-sklep — ADR 0094).
import os, re, sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tekst = open(os.path.join(REPO, "src", "wspolne", "k1_uslugi.h"), encoding="utf-8").read()
blok = tekst[tekst.index("#define K1_STREFY(X)"):]
blok = blok[:blok.index("\n\n")].replace("\\\n", " ")
for nr, obraz, reszta in sorted((int(m[1]), m[2], m[3]) for m in re.finditer(r'X\(\w+, *(\d+), *\d+, *\d+, *"([a-z0-9-]*)",(.*?)\)(?= *X\(|\s*$)', blok)):
    zrodlo = re.findall(r",\s*(WYDANIE|SKLEP)\s*,", reszta)
    if zrodlo and zrodlo[-1] == "SKLEP" and os.path.exists(os.path.join(REPO, "strefy", f"{obraz}.txt")):
        if sys.argv[1:] != ["--warstwy"]:
            print(nr, obraz)
            continue
        print(obraz)
        if os.path.exists(os.path.join(REPO, "strefy", f"{obraz}-en.txt")):
            print(f"{obraz}-en")
