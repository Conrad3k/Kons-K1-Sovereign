#!/usr/bin/env python3
# Notatki wydania na GitHubie (0.22.0 krok 6; dotąd w .github/workflows/k1.yml) — z wpisu wersji w CHANGELOG.md:
#
#   python3 -I scripts/notatki-wydania.py CHANGELOG.md WERSJA glowna|beta PODPIS ADRES_REPO   → Markdown na wyjściu
#   python3 -I scripts/notatki-wydania.py --tytul WERSJA glowna|beta                          → tytuł wydania
#
# Treść: wpis wersji (bez wiersza „Opis w K1:” — to zdanie K1 pokazuje sam), potem do czego jest każdy plik i stan
# podpisu. Wydanie Beta (ADR 0090 pkt 4): tytuł „Kons K1 <wersja> BETA” i zdanie, że to wydanie wstępne gałęzi Beta;
# wpis Bety ma nagłówek „## [<wersja>] BETA — <data>” (scripts/opisy-wersji.py czyta go tak samo). Brak wpisu wersji
# — błąd (kod 1): wydanie bez opisu nie wychodzi. Test: testy/host/test_wydania.sh.
import re, sys


def tytul(w, galaz):
    return f"Kons K1 {w}" + (" BETA" if galaz == "beta" else "")


def wpis(sciezka, w):
    czesci = re.split(r"^## \[(\d+\.\d+\.\d+)\][^\n]*\n", open(sciezka, encoding="utf-8").read(), flags=re.M)
    tekst = next((czesci[i + 1] for i in range(1, len(czesci) - 1, 2) if czesci[i] == w), None)
    if tekst is None:
        return None
    return re.sub(r"^Opis w K1:.*?(?:\n[ \t]*\n|\Z)", "", tekst.strip(), flags=re.M | re.S)


def main(a):
    if len(a) == 3 and a[0] == "--tytul" and a[2] in ("glowna", "beta"):
        print(tytul(a[1], a[2]))
        return 0
    if len(a) != 5 or a[2] not in ("glowna", "beta"):
        print("użycie: notatki-wydania.py CHANGELOG.md WERSJA glowna|beta PODPIS ADRES_REPO", file=sys.stderr)
        return 2
    sciezka, w, galaz, podpis, repo = a
    tekst = wpis(sciezka, w)
    if tekst is None:
        print(f"notatki-wydania: w {sciezka} nie ma wpisu {w}", file=sys.stderr)
        return 1
    print(f"## {tytul(w, galaz)}\n")
    if galaz == "beta":
        print("Wydanie wstępne gałęzi **Beta** — nowości wcześniej, mogą mieć błędy. Dostają je tylko laptopy, które w "
              "Ustawieniach → Aktualizacje wybrały gałąź Beta.\n")
    print(f"{tekst}\n\n### Pliki wydania\n")
    print("| Plik | Przeznaczenie |\n|---|---|")
    print(f"| `k1-{w}-usb.img.xz` | obraz na pendrive (co najmniej 2 GB) dla laptopa z UEFI: system i zaszyfrowane miejsce "
          "na dane; nagrywanie: Rufus albo balenaEtcher |")
    print(f"| `k1-{w}.iso` | obraz do maszyny wirtualnej (UEFI albo BIOS), bez zapisu danych |")
    print(f"| `k1-{w}.k1a`, `k1-ogloszenie*.bin` | aktualizacja przez sieć — pobiera je K1 (aplikacje ze Sklepu mają "
          "własne wersje w wydaniu `k1-sklep`) |")
    print("| `SHA256SUMS`, `*.sha256` | sumy kontrolne SHA-256 |\n")
    print(f"System: {podpis}. Instrukcja: [docs/INSTRUKCJA.md]({repo}/blob/k1-v{w}/docs/INSTRUKCJA.md); "
          f"pełna historia zmian: [CHANGELOG.md]({repo}/blob/k1-v{w}/CHANGELOG.md).")
    return 0


sys.exit(main(sys.argv[1:]))
