#!/usr/bin/env python3
"""K1 — komplet aplikacji ze Sklepu (0.26.0, ADR 0097).

Aplikacja ze Sklepu to wiersze w kilku tabelach i kilka plików. Czego brakuje, nie zawsze widać przy budowie: bez tabeli
pakietów aplikacja po cichu nie ma warstwy, bez wiersza programu jej strefa pokazuje wzór testowy. Ten skrypt bierze wiersze
K1_STREFY z `SKLEP` (src/wspolne/k1_uslugi.h) i dla każdej aplikacji mówi, czego nie ma i gdzie to dopisać:

  1. pakiety jej warstwy: APLIKACJE w scripts/odswiez-strefe.py i tabela strefy/<obraz>.txt (z osobną wersją angielską
     też APLIKACJE_EN i strefy/<obraz>-en.txt — ADR 0103; nazwa obrazu nie kończy się na „-en”);
  2. jej wersja: wiersz w strefy/sklep.txt;
  3. jej program: wiersz K1_APL_STREFY (src/strefa/gosc/aplikacja.h); PACZKA — też wiersz K1_APL_PACZKI i „MB od
     producenta” w K1_STREFY, WARSTWA — bez nich, a ścieżka programu cała (od „/”);
  4. jej ikona: K1_IK_<ikona> narysowana w src/przybornik/k1_ikony.c;
  5. teksty: opis w menu Start i w Sklepie;
  6. jej test scripts/test-<obraz>.sh i opis w docs/komponenty/sklep.md i docs/WYGLAD.md.

Odwrotnie: wiersz programu albo pakietów bez aplikacji też jest błędem. Aplikacja próbna (obraz testowy) musi mieć tylko
program. Miejsce w katalogu: K1_SKLEP_MAKS wpisów, po 1 + STARE_ZGODNOSCI na aplikację (scripts/katalog-sklepu.py).

Użycie: python3 -I scripts/sprawdz-aplikacje.py [KATALOG_REPO] — bez argumentu to repozytorium; kod 0 = komplet. Woła go
scripts/sprawdz-czytelnosc.py (punkt 16)."""
import os
import re
import subprocess
import sys

PROBNA = "aplikacja-probna"


def czytaj(repo, *sciezka):
    with open(os.path.join(repo, *sciezka), encoding="utf-8") as p:
        return p.read()


def wiersze_x(tekst, makro):
    """The rows X(...) of a table macro: each a list of its columns (texts without quotes, joined when split)."""
    od = tekst.index(f"#define {makro}(X)")
    blok = tekst[od:tekst.index("\n\n", od)]
    wynik, kolumny, gleb, i = [], None, 0, blok.index("(X)") + 3
    while i < len(blok):
        c = blok[i]
        if c == '"':  # a text: the rest of it after the closing quote may follow (adjacent literals)
            j = i + 1
            while blok[j] != '"' or blok[j - 1] == "\\":
                j += 1
            if kolumny is not None:
                kolumny[-1] += blok[i + 1:j]
            i = j
        elif c == "(":
            gleb += 1
            if gleb == 1:
                kolumny = [""]
            elif kolumny is not None:
                kolumny[-1] += c
        elif c == ")":
            gleb -= 1
            if gleb == 0:
                wynik.append([k.strip() for k in kolumny])
                kolumny = None
            else:
                kolumny[-1] += c
        elif c == "," and gleb == 1:
            kolumny.append("")
        elif kolumny is not None and c not in "\\\n":
            kolumny[-1] += c
        i += 1
    return wynik


def stala(tekst, nazwa):
    return int(re.search(rf"^(?:#define )?{nazwa}(?: = | +)(\d+)", tekst, re.M)[1])


def strefy_sklepu(repo):
    """The rows of K1_STREFY from the Sklep: obraz → name, title, icon, menu, description, MB of the maker's package."""
    wynik = {}
    for k in wiersze_x(czytaj(repo, "src", "wspolne", "k1_uslugi.h"), "K1_STREFY"):
        if k[-4] == "SKLEP":
            wynik[k[4]] = {"nazwa": k[0], "tytul": k[5], "ikona": k[11], "menu": k[13], "opis": k[-3], "mib": int(k[-2])}
    return wynik


def program(o, w, programy, paczki, brak):
    """The program of one application: its row and its package (or the lack of one)."""
    if o not in programy:
        return brak("wiersza K1_APL_STREFY (src/strefa/gosc/aplikacja.h) — strefa nie wie, co uruchomić")
    skad, sciezka = programy[o][1], programy[o][2]
    if skad == "PACZKA" and o not in paczki:
        brak("wiersza K1_APL_PACZKI (src/strefa/gosc/aplikacja.h) — skąd pobrać paczkę producenta")
    if skad == "PACZKA" and w["mib"] == 0:
        brak("liczby MB paczki producenta w K1_STREFY (przedostatnia kolumna) — Sklep nie powie, ile jeszcze pobierze")
    if skad == "WARSTWA" and (o in paczki or w["mib"] != 0):
        brak("zgodności: program z warstwy nie ma paczki producenta (K1_APL_PACZKI, przedostatnia kolumna K1_STREFY = 0)")
    if skad == "WARSTWA" and not sciezka.startswith("/"):
        brak("całej ścieżki programu w K1_APL_STREFY (WARSTWA: od „/”)")


def sprawdz(repo):
    bledy, strefy = [], strefy_sklepu(repo)
    naglowek = czytaj(repo, "src", "strefa", "gosc", "aplikacja.h")
    programy = {k[0]: k for k in wiersze_x(naglowek, "K1_APL_STREFY")}
    paczki = {k[0] for k in wiersze_x(naglowek, "K1_APL_PACZKI")}
    pakiety = set(subprocess.run([sys.executable, "-I", os.path.join(repo, "scripts", "odswiez-strefe.py"), "--aplikacje"],
                                 capture_output=True, text=True, check=True).stdout.split())
    wersje = {l.split()[0] for l in czytaj(repo, "strefy", "sklep.txt").splitlines() if l.strip() and l[0] != "#"}
    ikony = czytaj(repo, "src", "przybornik", "k1_ikony.c")
    opis, wyglad = czytaj(repo, "docs", "komponenty", "sklep.md"), czytaj(repo, "docs", "WYGLAD.md")
    for o, w in strefy.items():
        def brak(czego):
            bledy.append(f"aplikacja {o}: brak {czego}")
        program(o, w, programy, paczki, brak)
        if f"[K1_IK_{w['ikona']}]" not in ikony:
            brak(f"ikony K1_IK_{w['ikona']} w src/przybornik/k1_ikony.c (jej nazwa: src/wspolne/k1_ikony.h)")
        if not w["menu"] or not w["opis"]:
            brak("opisu w menu Start albo w Sklepie (K1_STREFY)")
        if o == PROBNA:
            continue
        if o not in pakiety:
            brak("korzeni pakietów (APLIKACJE w scripts/odswiez-strefe.py)")
        if not os.path.exists(os.path.join(repo, "strefy", f"{o}.txt")):
            brak(f"tabeli strefy/{o}.txt (python3 -I scripts/odswiez-strefe.py --tylko-aplikacje)")
        if o.endswith("-en"):
            brak("dobrej nazwy obrazu: „-en” na końcu oznacza angielską wersję innej aplikacji (ADR 0103)")
        if (f"{o}-en" in pakiety) != os.path.exists(os.path.join(repo, "strefy", f"{o}-en.txt")):
            brak(f"zgodności wersji angielskiej: APLIKACJE_EN w scripts/odswiez-strefe.py i tabela strefy/{o}-en.txt idą razem")
        if o not in wersje:
            brak(f"wersji w strefy/sklep.txt (python3 -I scripts/wersje-aplikacji.py --nowa {o} 1.0.0)")
        if not os.path.exists(os.path.join(repo, "scripts", f"test-{o}.sh")):
            brak(f"testu scripts/test-{o}.sh")
        if w["tytul"] not in opis:
            brak("opisu w docs/komponenty/sklep.md")
        if w["tytul"] not in wyglad:
            brak("wyglądu (ikona, kolor) w docs/WYGLAD.md")
    for tabela, obrazy in (("K1_APL_STREFY", programy), ("K1_APL_PACZKI", paczki),
                           ("APLIKACJE w odswiez-strefe.py", {p[:-3] if p.endswith("-en") else p for p in pakiety})):
        for o in sorted(set(obrazy) - strefy.keys()):
            bledy.append(f"{tabela}: „{o}” nie jest aplikacją ze Sklepu (K1_STREFY, SKLEP)")
    na_jedna = 1 + stala(czytaj(repo, "scripts", "katalog-sklepu.py"), "STARE_ZGODNOSCI")
    maks = stala(czytaj(repo, "src", "wspolne", "k1_sklep.h"), "K1_SKLEP_MAKS")
    if len(strefy.keys() - {PROBNA}) * na_jedna > maks:
        bledy.append(f"katalog Sklepu ma {maks} wpisów, po {na_jedna} na aplikację — potrzebny nowy format (ADR 0097 pkt 5)")
    return bledy


def main():
    repo = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    bledy = sprawdz(repo)
    for b in bledy:
        print(f"  {b}")
    sys.exit(1 if bledy else 0)


if __name__ == "__main__":
    main()
