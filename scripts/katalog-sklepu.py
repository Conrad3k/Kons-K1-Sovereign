#!/usr/bin/env python3
# Katalog Sklepu w wydaniu k1-sklep (0.25.0, ADR 0094) — dla .github/workflows/sklep.yml; bez GitHuba, więc też dla testu
# na hoście (testy/host/test_katalog_sklepu.sh). Aplikacje ze Sklepu mają własne wersje (strefy/sklep.txt): katalog gałęzi
# (k1-sklep2.bin Głównej, k1-sklep2-beta.bin Bety) zmienia się, gdy aplikacja dostaje nową wersję albo obraz bazowy nową
# zgodność — bez nowej wersji K1. Katalog trzyma dla każdej aplikacji wpis obecnej zgodności obrazu bazowego i najwyżej
# STARE_ZGODNOSCI wpisów wcześniejszych (laptopy, które jeszcze nie mają nowego K1); obrazy leżą w tym samym wydaniu pod
# nazwą k1-sklep-<obraz>-<16 cyfr skrótu>.img (adres składa K1: k1_sklep_cel_obrazu).
#
# 0.28.0 (ADR 0103): katalog na język. Zwykły katalog gałęzi jest polski i domyślny; angielski (k1-sklep2-en.bin,
# k1-sklep2-beta-en.bin) ma te same wpisy, a przy aplikacji z osobną wersją angielską (strefy/<obraz>-en.txt) — jej obraz.
# K1 po angielsku czyta angielski, a gdy go nie ma — domyślny. Polecenia „plan” i „zloz” z dopiskiem „en” robią angielski;
# „odbij” i „sprzataj” są te same dla każdego katalogu.
#
#   katalog-sklepu.py plan STARY [en]                  — obrazy do zbudowania (po jednym w wierszu): te, których
#                                                        wersji z strefy/sklep.txt nie ma w katalogu STARY dla zgodności
#                                                        obrazu bazowego tego drzewa (ani wersji nowszej); „en”: tylko
#                                                        osobne wersje angielskie (<obraz>-en)
#   katalog-sklepu.py zloz GALAZ STARY WYNIK CZAS WYJ [en DOMYSLNY]
#                                                      — nowy katalog gałęzi z warstw zbudowanych w WYNIK (build/wynik);
#                                                        wypisuje „PLIK NAZWA” obrazów do wysłania do wydania;
#                                                        „en”: angielski, z wpisami aplikacji o jednej wersji z katalogu
#                                                        DOMYSLNY (nowego, tej samej gałęzi)
#   katalog-sklepu.py odbij STARY ZRODLO ZGODNOSC CZAS WYJ — katalog Bety z wpisami Głównej (ZRODLO) dla zgodności
#                                                        ZGODNOSC, gdy są nowsze od wpisów Bety (robot aplikacji pracuje
#                                                        na main; Główna ma pierwszeństwo, Beta z własną nowszą wersją
#                                                        zostaje przy swojej)
#   katalog-sklepu.py sprzataj CZAS STAN ZASOBY USUN NOWY_STAN KATALOG… — obrazy, których żaden katalog nie wymienia od
#                                                        ponad 8 dni (K1 bierze katalog podpisany najwyżej 7 dni temu)
#
# STARY i ZRODLO mogą nie istnieć (pierwszy katalog). Katalogi czyta i podpisuje narzedzia/wydanie (K1_WYDANIE, domyślnie
# build/obj/wydanie; klucz — sekret K1_KLUCZ_PODPISU w środowisku: bez niego katalog bez podpisu, K1 go nie przyjmie).
import os, re, subprocess, sys, tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WYDANIE = os.environ.get("K1_WYDANIE", os.path.join(REPO, "build", "obj", "wydanie"))
STARE_ZGODNOSCI = 2           # entries of earlier base images kept per application
ODSTAWIONY = 8 * 86400        # an unreferenced image stays this long (a catalog is valid 7 days)
OBRAZ = re.compile(r"k1-sklep-[a-z0-9-]{1,32}-([0-9a-f]{16})\.img")


def w(t):
    """A version "X.Y.Z" (or "0") as a number to compare."""
    return tuple(int(x) for x in t.split(".")) if t != "0" else (0, 0, 0)


def wpisy(plik):
    """The entries of a catalog: dicts nr, wersja, min, baza, linia (in the catalog's order); [] when there is none."""
    if not os.path.exists(plik):
        return []
    r = subprocess.run([WYDANIE, "pokaz-sklep", plik], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"katalog-sklepu: {plik} — {r.stderr.strip()}")
    wynik = []
    for l in r.stdout.splitlines():
        p = l.split("\t")
        if p[0] == "katalog" and p[1] != "2":
            sys.exit(f"katalog-sklepu: {plik} nie jest katalogiem formatu 2")
        if p[0] == "wpis":
            wynik.append({"nr": int(p[1]), "wersja": p[2], "min": p[3], "baza": p[4], "linia": p[5]})
    return wynik


def aplikacje():
    """This tree's applications: (nr, obraz, wersja, od_k1) from scripts/wersje-aplikacji.py."""
    r = subprocess.run([sys.executable, "-I", os.path.join(REPO, "scripts", "wersje-aplikacji.py")],
                       capture_output=True, text=True, check=True)
    return [(int(p[0]), p[1], p[2], p[3]) for p in (l.split() for l in r.stdout.splitlines() if l.strip())]


def zgodnosc():
    r = subprocess.run([sys.executable, "-I", os.path.join(REPO, "scripts", "zgodnosc-bazy.py")],
                       capture_output=True, text=True, check=True)
    return r.stdout.strip()


def jest_nowsza_albo_ta(stare, nr, baza, wersja):
    return any(e["nr"] == nr and e["baza"] == baza and w(e["wersja"]) >= w(wersja) for e in stare)


def scal(stare, nowe):
    """The new entries first, then each application's earlier ones: its entry of another base (at most
    STARE_ZGODNOSCI) — never a second one for a base the new entries have. Sorted by the zone's number (stable)."""
    wynik = list(nowe)
    for e in stare:
        if any(n["nr"] == e["nr"] and n["baza"] == e["baza"] for n in wynik):
            continue
        if sum(1 for n in wynik if n["nr"] == e["nr"] and n not in nowe) < STARE_ZGODNOSCI:
            wynik.append(e)
    return sorted(wynik, key=lambda e: e["nr"])


def zapisz(galaz, lista, czas, wyj):
    with tempfile.TemporaryDirectory() as t:
        argumenty = []
        for i, e in enumerate(lista):
            b, l = os.path.join(t, f"{i}.baza"), os.path.join(t, f"{i}.linia")
            with open(b, "w") as f:
                f.write(e["baza"] + "\n")
            with open(l, "w") as f:
                f.write(e["linia"] + "\n")
            argumenty += [str(e["nr"]), e["wersja"], e["min"], b, l]
        r = subprocess.run([WYDANIE, "--galaz", galaz, "sklep", str(czas), wyj] + argumenty, capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit(f"katalog-sklepu: wydanie sklep — {r.stderr.strip()}")
        print(r.stdout.strip(), file=sys.stderr)


def nazwa(obraz, linia):
    return f"k1-sklep-{obraz}-{linia[:16]}.img"


def osobna_angielska(obraz):
    return os.path.exists(os.path.join(REPO, "strefy", f"{obraz}-en.txt"))


def plan(stary, angielski):
    stare, baza = wpisy(stary), zgodnosc()
    for nr, obraz, wersja, _ in aplikacje():
        if (not angielski or osobna_angielska(obraz)) and not jest_nowsza_albo_ta(stare, nr, baza, wersja):
            print(obraz + ("-en" if angielski else ""))


def zloz(galaz, stary, wynik, czas, wyj, domyslny=None):
    stare = wpisy(stary)
    with open(os.path.join(wynik, "strefa-baza.zgodnosc")) as f:
        baza = f.read().strip()
    if baza != zgodnosc():
        sys.exit("katalog-sklepu: warstwy w WYNIK są dla innego obrazu bazowego niż strefy/baza.txt tego drzewa")
    nowe, wyslij, wspolne = [], [], []  # wspolne: whole entries of the default catalog, the earlier bases' too
    for nr, obraz, wersja, od_k1 in aplikacje():
        if domyslny is not None and not osobna_angielska(obraz):
            wspolne += [e for e in wpisy(domyslny) if e["nr"] == nr]
            continue
        if jest_nowsza_albo_ta(stare, nr, baza, wersja):
            nowe += [e for e in stare if e["nr"] == nr and e["baza"] == baza]
            continue
        plik = os.path.join(wynik, f"k1-sklep-{obraz}{'' if domyslny is None else '-en'}.img")
        with open(plik + ".linia") as f:
            linia = f.read().strip()
        nowe.append({"nr": nr, "wersja": wersja, "min": od_k1, "baza": baza, "linia": linia})
        wyslij.append(f"{plik} {nazwa(obraz, linia)}")
    numery = {nr for nr, _, _, _ in aplikacje()} - {e["nr"] for e in wspolne}
    lista = scal([e for e in stare if e["nr"] in numery], nowe) + wspolne
    zapisz(galaz, sorted(lista, key=lambda e: e["nr"]), czas, wyj)
    for l in wyslij:
        print(l)


def odbij(stary, zrodlo, baza, czas, wyj):
    stare, glowna = wpisy(stary), wpisy(zrodlo)
    nowe = []
    for e in glowna:
        if e["baza"] == baza and not jest_nowsza_albo_ta(stare, e["nr"], baza, e["wersja"]):
            nowe.append(e)
    if not nowe:
        print("katalog-sklepu: Beta ma już te wersje albo nowsze — bez zmian", file=sys.stderr)
        return
    nowe += [e for e in stare if e["baza"] == baza and not any(n["nr"] == e["nr"] for n in nowe)]
    zapisz("beta", scal(stare, nowe), czas, wyj)


def sprzataj(czas, stan, zasoby, usun, nowy_stan, katalogi):
    skroty = {e["linia"][:16] for k in katalogi for e in wpisy(k)}
    od = {}
    if os.path.exists(stan):
        with open(stan) as f:
            for l in f:
                p = l.split()
                if len(p) == 2 and OBRAZ.fullmatch(p[0]) and p[1].isdigit():
                    od[p[0]] = int(p[1])
    with open(zasoby) as f:
        obrazy = [l.strip() for l in f if OBRAZ.fullmatch(l.strip())]
    with open(usun, "w") as u, open(nowy_stan, "w") as s:
        # The header keeps the file non-empty: GitHub rejects an empty release asset (HTTP 400). Reading skips it.
        s.write("# k1-sklep: obrazy bez wpisu w katalogach (nazwa, od kiedy), usuwane po 8 dniach\n")
        for o in sorted(obrazy):
            if OBRAZ.fullmatch(o)[1] in skroty:
                continue
            t = od.get(o, czas)
            if czas - t > ODSTAWIONY:
                u.write(o + "\n")
            else:
                s.write(f"{o} {t}\n")


def main():
    a = sys.argv[1:]
    if a[:1] == ["plan"] and a[2:] in ([], ["en"]) and len(a) > 1:
        plan(a[1], len(a) == 3)
    elif a[:1] == ["zloz"] and (len(a) == 6 or (len(a) == 8 and a[6] == "en")) and a[1] in ("glowna", "beta"):
        zloz(a[1], a[2], a[3], int(a[4]), a[5], a[7] if len(a) == 8 else None)
    elif a[:1] == ["odbij"] and len(a) == 6:
        odbij(a[1], a[2], a[3], int(a[4]), a[5])
    elif a[:1] == ["sprzataj"] and len(a) >= 7:
        sprzataj(int(a[1]), a[2], a[3], a[4], a[5], a[6:])
    else:
        sys.exit("użycie: katalog-sklepu.py plan STARY [en] | zloz glowna|beta STARY WYNIK CZAS WYJ [en DOMYSLNY] | "
                 "odbij STARY ZRODLO ZGODNOSC CZAS WYJ | sprzataj CZAS STAN ZASOBY USUN NOWY_STAN KATALOG…")


if __name__ == "__main__":
    main()
