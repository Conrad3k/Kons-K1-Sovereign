#!/usr/bin/env python3
"""K1 — komplet rodzin kart graficznych (0.31.5, ADR 0126).

Rodzina kart (sterownik jądra) to wiersz K1_RODZINY_KART (src/wspolne/k1_rodziny_kart.h). Wiersz MOST obiecuje szybką
grafikę w strefach, więc musi mieć wszystko, co do niej należy. Ten skrypt mówi, czego nie ma i gdzie to dopisać:

  1. sterownik w jądrze K1: CONFIG_DRM_<STEROWNIK>=y w jadro/k1.config;
  2. format próśb i ich sprawdzanie: src/wspolne/k1_posr_<sterownik>.h i .c;
  3. plik pośrednika src/posrednik/<sterownik>.c z `const struct rodzina rodzina_<NAZWA>`;
  4. lista ioctl klatki K1_IOCTLE_POSR_<NAZWA> (src/nadzorca/ioctle_karty.h): te same numery, których używa plik rodziny;
  5. część capsetu dla Mesy strefy: czesc_<NAZWA> (src/strefa/gpu_capset.c);
  6. testy: testy/host/test_posrednik_<sterownik>.c i fuzz_posrednik_<sterownik>.c (na listach w Makefile), prośby
     rodziny w testy/host/test_rodziny_kart.c (proba_<NAZWA>) i jej udawana karta (karta_falszywa.h);
  7. opis: wiersz w tabeli rodzin w docs/komponenty/szybka-grafika.md.

Odwrotnie: nazwa sterownika albo numer rodziny w kodzie poza jej plikami to też błąd — wiedza o karcie ma jedno miejsce,
tabelę. Wiersz BEZ (karta znana, mostu jeszcze nie ma) musi mieć tylko opis.

Użycie: python3 -I scripts/sprawdz-karty.py [KATALOG_REPO] — kod 0 = komplet (woła go scripts/sprawdz-czytelnosc.py);
        python3 -I scripts/sprawdz-karty.py --plan <sterownik> — co trzeba dopisać, żeby rodzina BEZ dostała most."""
import glob
import os
import re
import sys

# Where a driver's name or a family's number may stand besides its own files: the table, the test engine (it plays an
# Intel card), the kernel's log lines nadzorca keeps, the decoder's own driver.
WOLNO = ("src/wspolne/k1_rodziny_kart.h", "src/posrednik/testowy.c", "src/nadzorca/linia_jadra.c")
CZESC_WSPOLNA = ("main.c", "prosby.c", "zasoby.c", "karta.c", "plot.c", "praca.c", "wysylka.c", "rodziny.c")


def czytaj(repo, sciezka):
    try:
        with open(os.path.join(repo, sciezka), encoding="utf-8") as p:
            return p.read()
    except OSError:
        return ""


def bez_komentarzy(kod):
    return re.sub(r"/\*.*?\*/|//[^\n]*", "", kod, flags=re.S)


def rodziny(repo):
    """The rows of the table: name, driver, whether it has the bridge."""
    t = czytaj(repo, "src/wspolne/k1_rodziny_kart.h")
    od = t.find("#define K1_RODZINY_KART(X)")
    blok = t[od:t.find("\n\n", od)]
    return [(m[1], m[2], m[3] == "MOST") for m in
            re.finditer(r'X\((\w+), \d+, "(\w+)", "[^"]*", 0x[0-9a-f]+, (MOST|BEZ),', blok)]


def ioctle(kod):
    return set(re.findall(r"\bDRM_IOCTL_\w+", bez_komentarzy(kod))) - {"DRM_IOCTL_I915_", "DRM_IOCTL_AMDGPU_"}


def lista(naglowek, nazwa):
    """The names in the macro K1_IOCTLE_POSR_<nazwa>."""
    m = re.search(rf"#define K1_IOCTLE_POSR_{nazwa}\b((?:[^\n]*\\\n)*[^\n]*)", naglowek)
    return None if m is None else set(re.findall(r"\bDRM_IOCTL_\w+", m[1]))


def braki_listy(repo, nazwa, ster):
    naglowek = czytaj(repo, "src/nadzorca/ioctle_karty.h")
    jej, wspolna = lista(naglowek, nazwa), lista(naglowek, "WSPOLNE") or set()
    if jej is None:
        return [f"brak listy K1_IOCTLE_POSR_{nazwa} w src/nadzorca/ioctle_karty.h"]
    z_tabeli = set()  # the simple ioctls of the family's own table (K1_POSR_<...>_IOCTLE in k1_posr_<driver>.h)
    if re.search(rf"#define K1_IOCTLE_POSR_{nazwa}\b(?:[^\n]*\\\n)*[^\n]*K1_POSR_\w+_IOCTLE\(", naglowek):
        t = czytaj(repo, f"src/wspolne/k1_posr_{ster}.h")
        od = t.find("_IOCTLE(X)")
        z_tabeli = {f"DRM_IOCTL_{ster.upper()}_{n}" for n in re.findall(r"X\((\w+), 0x", t[od:t.find("\n#define", od)])}
    uzywa = set()
    for p in glob.glob(os.path.join(repo, "src/posrednik", f"{ster}*.c")):
        uzywa |= ioctle(czytaj(repo, p))
    return ([f"{i} jest w src/posrednik/{ster}*.c, a nie ma go na liście K1_IOCTLE_POSR_{nazwa}"
             for i in sorted(uzywa - jej - wspolna - z_tabeli)] +
            [f"{i} jest na liście K1_IOCTLE_POSR_{nazwa}, a pliki rodziny go nie używają" for i in sorted(jej - uzywa)])


def braki(repo, nazwa, ster):
    """What a family with the bridge does not have yet."""
    makefile = czytaj(repo, "Makefile")
    b = []
    if not re.search(rf"^CONFIG_DRM_{ster.upper()}=[ym]$", czytaj(repo, "jadro/k1.config"), re.M):
        b.append(f"brak sterownika w jądrze: CONFIG_DRM_{ster.upper()}=y/m w jadro/k1.config")
    for p in (f"src/wspolne/k1_posr_{ster}.h", f"src/wspolne/k1_posr_{ster}.c", f"src/posrednik/{ster}.c",
              f"testy/host/test_posrednik_{ster}.c", f"testy/host/fuzz_posrednik_{ster}.c"):
        if not czytaj(repo, p):
            b.append(f"brak pliku {p}")
    if f"const struct rodzina rodzina_{nazwa} =" not in czytaj(repo, f"src/posrednik/{ster}.c"):
        b.append(f"brak `const struct rodzina rodzina_{nazwa}` w src/posrednik/{ster}.c")
    b += braki_listy(repo, nazwa, ster)
    if f" czesc_{nazwa}(" not in czytaj(repo, "src/strefa/gpu_capset.c"):
        b.append(f"brak części capsetu czesc_{nazwa} w src/strefa/gpu_capset.c")
    if f"test_posrednik_{ster} " not in makefile:
        b.append(f"test_posrednik_{ster} nie jest na liście TESTY_HOST w Makefile")
    if f"FUZZ_ZR_posrednik_{ster} " not in makefile:
        b.append(f"brak FUZZ_ZR_posrednik_{ster} w Makefile")
    if f"proba_{nazwa} =" not in czytaj(repo, "testy/host/test_rodziny_kart.c"):
        b.append(f"brak próśb rodziny (proba_{nazwa}) w testy/host/test_rodziny_kart.c")
    if f"K1_POSR_RODZINA_{nazwa}" not in czytaj(repo, "testy/host/karta_falszywa.h"):
        b.append(f"udawana karta nie zna rodziny {nazwa} (testy/host/karta_falszywa.h)")
    return b


def opis(repo, ster):
    return [] if re.search(rf"^\| `{ster}` \|", czytaj(repo, "docs/komponenty/szybka-grafika.md"), re.M) else [
        f"brak wiersza `{ster}` w tabeli rodzin kart (docs/komponenty/szybka-grafika.md)"]


def wyjatki(repo, tabela):
    """A driver's name in quotes or a family's number in the code outside the family's own files."""
    b = []
    for p in sorted(glob.glob(os.path.join(repo, "src", "**", "*.[ch]"), recursive=True)):
        r = os.path.relpath(p, repo)
        if r in WOLNO or r.startswith("src/zewnetrzne/"):
            continue
        kod = bez_komentarzy(czytaj(repo, r))
        for nazwa, ster, _ in tabela:
            swoje = re.match(rf"src/(posrednik|wspolne)/(k1_posr_)?{ster}\w*\.[ch]$", r)
            if not swoje and (f'"{ster}"' in kod or re.search(rf"\bK1_POSR_RODZINA_{nazwa}\b", kod)):
                b.append(f"{r}: wie o karcie `{ster}` samo — zapytaj tabelę (k1_rodziny_kart.h: k1_rodzina_kart)")
        if r.startswith("src/posrednik/") and os.path.basename(r) in CZESC_WSPOLNA and re.search(r"DRM_IOCTL_(I915|AMDGPU)_", kod):
            b.append(f"{r}: wywołanie jednego sterownika we wspólnej części pośrednika (posrednik.h: struct rodzina)")
    return b


def main():
    arg = sys.argv[1:]
    plan = arg[1] if len(arg) >= 2 and arg[0] == "--plan" else None
    repo = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..") if plan or not arg else arg[0]
    tabela = rodziny(repo)
    if not tabela:
        sys.exit("[k1] sprawdz-karty: nie umiem odczytać K1_RODZINY_KART (src/wspolne/k1_rodziny_kart.h)")
    if plan:
        wiersz = [w for w in tabela if w[1] == plan]
        if not wiersz:
            sys.exit(f"[k1] nie ma sterownika {plan} w K1_RODZINY_KART — zacznij od wiersza")
        print(f"Do mostu rodziny {wiersz[0][0]} (sterownik {plan}) brakuje:")
        for b in braki(repo, wiersz[0][0], plan):
            print("  - " + b)
        if not wiersz[0][2]:
            print("  - na końcu: BEZ → MOST w jej wierszu, z typem kontekstu Mesy (VIRTGPU_DRM_CONTEXT_*)")
        return
    bledy = []
    for nazwa, ster, most in tabela:
        bledy += [f"karta {ster}: {b}" for b in (braki(repo, nazwa, ster) if most else []) + opis(repo, ster)]
    bledy += wyjatki(repo, tabela)
    for b in bledy:
        print(b)
    if bledy:
        sys.exit(1)
    print(f"karty graficzne: OK ({sum(m for _, _, m in tabela)} rodziny z mostem, {sum(not m for _, _, m in tabela)} czekają na most)")


if __name__ == "__main__":
    main()
