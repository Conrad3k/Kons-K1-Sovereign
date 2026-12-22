#!/usr/bin/env python3
# Wersje aplikacji ze Sklepu (0.25.0, ADR 0094) — tabela strefy/sklep.txt. Każda aplikacja ze Sklepu ma własną wersję,
# niezależną od wydań K1: nowa wersja aplikacji trafia do katalogu Sklepu (wydanie k1-sklep, .github/workflows/sklep.yml)
# bez nowej wersji K1. Wiersz tabeli: „obraz wersja od_k1 suma” —
#   obraz  nazwa obrazu z wiersza K1_STREFY (zrodlo = SKLEP) i tabeli pakietów strefy/<obraz>.txt;
#   wersja X.Y.Z (każda liczba 0–255, nie 0.0.0);
#   od_k1  najstarsza wersja K1, na której ta wersja działa (X.Y.Z), albo 0 — każda, która czyta katalog;
#   suma   SHA-256 wierszy pakietów tabeli strefy/<obraz>.txt (bez komentarzy — migawka się zmienia), a gdy aplikacja ma
#          osobną wersję angielską (0.28.0, ADR 0103) — też strefy/<obraz>-en.txt; wersja jest jedna dla obu języków.
#          Tabela nie zmieni się bez nowej wersji (pilnuje scripts/sprawdz-czytelnosc.py, punkt 15).
#
#   python3 -I scripts/wersje-aplikacji.py                 — „nr obraz wersja od_k1” każdej aplikacji, rosnąco po nr
#   … --sprawdz                                            — tabela zgodna z aplikacjami i ich tabelami pakietów
#   … --nowa OBRAZ [WERSJA]                                — nowa wersja (domyślnie PATCH + 1) i suma obecnej tabeli;
#                                                            aplikacja bez wiersza dostaje go tu (pierwsza wersja: 1.0.0);
#                                                            OBRAZ-en — ta sama aplikacja, nowa wersja tylko, gdy jej
#                                                            jeszcze nie ma (roboty podają nazwy tabel po kolei)
import hashlib, os, re, subprocess, sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WERSJA = re.compile(r"(\d{1,3})\.(\d{1,3})\.(\d{1,3})")


def wersja_dobra(t, zero=False):
    m = WERSJA.fullmatch(t)
    if not m or any(int(x) > 255 for x in m.groups()):
        return zero and t == "0"
    return zero or t != "0.0.0"


def aplikacje(repo):
    w = subprocess.run([sys.executable, "-I", os.path.join(repo, "scripts", "aplikacje-sklepu.py")],
                       capture_output=True, text=True, check=True)
    return [(int(nr), obraz) for nr, obraz in (l.split() for l in w.stdout.splitlines() if l.strip())]


def suma_tabeli(repo, obraz):
    wiersze = ""
    for plik in (f"{obraz}.txt", f"{obraz}-en.txt"):  # 0.28.0: both languages, one version
        sciezka = os.path.join(repo, "strefy", plik)
        if plik.endswith("-en.txt"):
            if not os.path.exists(sciezka):
                continue
            wiersze += "en\n"
        with open(sciezka, encoding="utf-8") as t:
            wiersze += "".join(l for l in t if l.strip() and not l.startswith("#"))
    return hashlib.sha256(wiersze.encode()).hexdigest()


def tabela(repo):
    """The rows of strefy/sklep.txt: obraz → [wersja, od_k1, suma]; a bad line ends with a message."""
    wynik = {}
    with open(os.path.join(repo, "strefy", "sklep.txt"), encoding="utf-8") as t:
        for i, l in enumerate(t, 1):
            if not l.strip() or l.startswith("#"):
                continue
            p = l.split()
            if len(p) != 4 or p[0] in wynik:
                sys.exit(f"strefy/sklep.txt:{i}: wiersz „obraz wersja od_k1 suma”, każdy obraz raz")
            wynik[p[0]] = p[1:]
    return wynik


def sprawdz(repo):
    bledy, t = [], tabela(repo)
    apl = {o for _, o in aplikacje(repo)}
    for o in sorted(apl - t.keys()):
        bledy.append(f"strefy/sklep.txt: brak wiersza aplikacji „{o}” (scripts/wersje-aplikacji.py --nowa {o} 1.0.0)")
    for o in sorted(t.keys() - apl):
        bledy.append(f"strefy/sklep.txt: „{o}” nie jest aplikacją ze Sklepu z tabelą pakietów (scripts/aplikacje-sklepu.py)")
    for o in sorted(t.keys() & apl):
        wersja, od_k1, suma = t[o]
        if not wersja_dobra(wersja):
            bledy.append(f"strefy/sklep.txt: {o}: zła wersja „{wersja}” (X.Y.Z, liczby 0–255, nie 0.0.0)")
        if not wersja_dobra(od_k1, zero=True):
            bledy.append(f"strefy/sklep.txt: {o}: złe od_k1 „{od_k1}” (X.Y.Z albo 0)")
        if suma != suma_tabeli(repo, o):
            bledy.append(f"strefy/sklep.txt: {o}: tabela strefy/{o}.txt zmieniona bez nowej wersji aplikacji "
                         f"(scripts/wersje-aplikacji.py --nowa {o})")
    return bledy


def nowa(repo, obraz, wersja=None):
    t = tabela(repo)
    if obraz.endswith("-en"):
        obraz = obraz[:-3]
        if wersja is None and obraz in t and t[obraz][2] == suma_tabeli(repo, obraz):
            print(f"{obraz} {t[obraz][0]}")
            return
    if obraz not in t and obraz not in {o for _, o in aplikacje(repo)}:
        sys.exit(f"wersje-aplikacji: „{obraz}” nie jest aplikacją ze Sklepu z tabelą strefy/{obraz}.txt")
    if obraz not in t:
        wersja = wersja or "1.0.0"
    if wersja is None:
        x, y, z = (int(v) for v in t[obraz][0].split("."))
        if z == 255:
            sys.exit(f"wersje-aplikacji: {obraz} {t[obraz][0]} — PATCH 255, następną wersję wybiera człowiek")
        wersja = f"{x}.{y}.{z + 1}"
    if not wersja_dobra(wersja):
        sys.exit(f"wersje-aplikacji: zła wersja „{wersja}”")
    suma = suma_tabeli(repo, obraz)
    sciezka = os.path.join(repo, "strefy", "sklep.txt")
    with open(sciezka, encoding="utf-8") as f:
        wiersze = f.readlines()
    for i, l in enumerate(wiersze):
        p = l.split()
        if p and not l.startswith("#") and p[0] == obraz:
            wiersze[i] = f"{obraz} {wersja} {p[2]} {suma}\n"
    if obraz not in t:
        wiersze.append(f"{obraz} {wersja} 0 {suma}\n")
    with open(sciezka, "w", encoding="utf-8") as f:
        f.writelines(wiersze)
    print(f"{obraz} {wersja}")


def main():
    a = sys.argv[1:]
    if not a:
        t = tabela(REPO)
        for nr, o in aplikacje(REPO):
            if o in t:
                print(nr, o, t[o][0], t[o][1])
    elif a == ["--sprawdz"]:
        bledy = sprawdz(REPO)
        for b in bledy:
            print(b)
        sys.exit(1 if bledy else 0)
    elif a[0] == "--nowa" and len(a) in (2, 3):
        nowa(REPO, a[1], a[2] if len(a) == 3 else None)
    else:
        sys.exit("użycie: wersje-aplikacji.py [--sprawdz | --nowa OBRAZ [WERSJA]]")


if __name__ == "__main__":
    main()
