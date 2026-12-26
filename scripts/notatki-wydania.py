#!/usr/bin/env python3
# Notatki wydania na GitHubie (0.22.0 krok 6) — z wpisu wersji w CHANGELOG.md:
#
#   python3 -I scripts/notatki-wydania.py CHANGELOG.md WERSJA glowna|beta PODPIS ADRES_REPO   → Markdown na wyjściu
#   python3 -I scripts/notatki-wydania.py --tytul WERSJA glowna|beta                          → tytuł wydania
#
# Układ (decyzja właściciela 2026-12-25): najpierw całość po angielsku, niżej to samo po polsku. Każda część to zmiany z wpisu (bez wiersza
# „Opis w K1:” — to zdanie K1 pokazuje sam), do czego jest każdy plik i stan podpisu. Granicą we wpisie jest nagłówek
# „### Po polsku”; wpis bez niego (wersje do 0.29) jest cały po polsku i idzie do części polskiej. Wydanie Beta
# (ADR 0090 pkt 4): tytuł „Kons K1 <wersja> BETA” i zdanie, że to wydanie wstępne gałęzi Beta; wpis Bety ma nagłówek
# „## [<wersja>] BETA — <data>” (scripts/opisy-wersji.py czyta go tak samo). Brak wpisu wersji — błąd (kod 1): wydanie
# bez opisu nie wychodzi. Test: testy/host/test_wydania.sh.
import re, sys

PODPISY_EN = {  # K1_PODPIS (.github/workflows/k1.yml) → English
    "podpisane kluczem K1": "signed with the K1 key",
    "wersja deweloperska (bez podpisu — brak sekretu K1_KLUCZ_PODPISU)": "a development build, not signed",
}


def tytul(w, galaz):
    return f"Kons K1 {w}" + (" BETA" if galaz == "beta" else "")


def wpis(sciezka, w):
    """(angielski, polski) opis wersji; angielski pusty, gdy wpis go nie ma. None: nie ma wpisu."""
    czesci = re.split(r"^## \[(\d+\.\d+\.\d+)\][^\n]*\n", open(sciezka, encoding="utf-8").read(), flags=re.M)
    tekst = next((czesci[i + 1] for i in range(1, len(czesci) - 1, 2) if czesci[i] == w), None)
    if tekst is None:
        return None
    tekst = re.sub(r"^Opis w K1:.*?(?:\n[ \t]*\n|\Z)", "", tekst.strip(), flags=re.M | re.S)
    ang, _, pol = tekst.rpartition("\n### Po polsku\n")
    return ang.strip(), pol.strip()


def po_angielsku(opis, w, galaz, podpis, repo):
    if galaz == "beta":
        print("Pre-release of the **Beta** branch: new features earlier, but they may have bugs. Only computers that chose "
              "the Beta branch in Settings → Updates get it.\n")
    print(f"{opis or 'The changes are described in Polish below.'}\n\n### Release files\n")
    print("| File | What it is for |\n|---|---|")
    print(f"| `k1-{w}-usb.img.xz` | image for a USB stick (at least 2 GB) for a UEFI laptop: the system and an encrypted "
          "place for your data. Write it with Rufus or balenaEtcher |")
    print(f"| `k1-{w}.iso` | image for a virtual machine (UEFI or BIOS), saves no data |")
    print(f"| `k1-{w}.k1a`, `k1-ogloszenie*.bin` | the update K1 downloads by itself (Store apps have their own versions "
          "in the `k1-sklep` release) |")
    print("| `SHA256SUMS`, `*.sha256` | SHA-256 checksums |\n")
    print(f"System: {PODPISY_EN.get(podpis, podpis)}. More: [README]({repo}/blob/k1-v{w}/README.en.md), "
          f"[CHANGELOG.md]({repo}/blob/k1-v{w}/CHANGELOG.md).")


def po_polsku(opis, w, galaz, podpis, repo):
    if galaz == "beta":
        print("Wydanie wstępne gałęzi **Beta** — nowości wcześniej, mogą mieć błędy. Dostają je tylko laptopy, które w "
              "Ustawieniach → Aktualizacje wybrały gałąź Beta.\n")
    print(f"{opis}\n\n### Pliki wydania\n")
    print("| Plik | Przeznaczenie |\n|---|---|")
    print(f"| `k1-{w}-usb.img.xz` | obraz na pendrive (co najmniej 2 GB) dla laptopa z UEFI: system i zaszyfrowane miejsce "
          "na dane; nagrywanie: Rufus albo balenaEtcher |")
    print(f"| `k1-{w}.iso` | obraz do maszyny wirtualnej (UEFI albo BIOS), bez zapisu danych |")
    print(f"| `k1-{w}.k1a`, `k1-ogloszenie*.bin` | aktualizacja przez sieć — pobiera je K1 (aplikacje ze Sklepu mają "
          "własne wersje w wydaniu `k1-sklep`) |")
    print("| `SHA256SUMS`, `*.sha256` | sumy kontrolne SHA-256 |\n")
    print(f"System: {podpis}. Instrukcja: [docs/INSTRUKCJA.md]({repo}/blob/k1-v{w}/docs/INSTRUKCJA.md); "
          f"pełna historia zmian: [CHANGELOG.md]({repo}/blob/k1-v{w}/CHANGELOG.md).")


def main(a):
    if len(a) == 3 and a[0] == "--tytul" and a[2] in ("glowna", "beta"):
        print(tytul(a[1], a[2]))
        return 0
    if len(a) != 5 or a[2] not in ("glowna", "beta"):
        print("użycie: notatki-wydania.py CHANGELOG.md WERSJA glowna|beta PODPIS ADRES_REPO", file=sys.stderr)
        return 2
    sciezka, w, galaz, podpis, repo = a
    opisy = wpis(sciezka, w)
    if opisy is None:
        print(f"notatki-wydania: w {sciezka} nie ma wpisu {w}", file=sys.stderr)
        return 1
    print(f"## {tytul(w, galaz)}\n")
    po_angielsku(opisy[0], w, galaz, podpis, repo)
    print("\n---\n\n## Po polsku\n")
    po_polsku(opisy[1], w, galaz, podpis, repo)
    return 0


sys.exit(main(sys.argv[1:]))
