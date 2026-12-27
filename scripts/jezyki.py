#!/usr/bin/env python3
"""Dwa języki K1 (0.28.0, ADR 0100): polski tekst jest w kodzie, angielski w tabelach jezyki/angielski/*.txt.

W kodzie (src/wspolne/k1_jezyk.h):
  T("tekst")              tekst dla użytkownika — w języku, który wybrał;
  TS("tekst")             to samo w stałej tabeli (tam funkcji wołać nie wolno): tłumaczy go k1_t(…) przy rysowaniu;
  TK("kontekst", "tekst") ten sam polski tekst, który w różnych miejscach ma inny angielski;
  tabele X(…) z TABELE_X (niżej): wybrane pola wierszy — tłumaczy je k1_t(…) przy rysowaniu.
W tabeli angielskiej, po jednym wpisie:
  "Menu Start" = "Start menu"
  "Wyłącz" [komputer] = "Shut down"       — wpis dla TK("komputer", "Wyłącz")
  "długi tekst"
      = "long text"                       — znak równości może zacząć następny wiersz
Napisy zapisuje się jak w C (\\n, \\", %d, %%). Wiersz od # to komentarz.

Użycie:
  python3 -I scripts/jezyki.py sprawdz  [REPO]            kod 0: każdy tekst ma parę, żaden widoczny nie stoi poza T/TS/TK
  python3 -I scripts/jezyki.py brakuje  [REPO]            wpisy do uzupełnienia, gotowe do wklejenia (z nazwą pliku)
  python3 -I scripts/jezyki.py generuj  [REPO] > plik.c   dane dla programów (Makefile); odmowa, gdy czegoś brakuje
Sprawdza to scripts/sprawdz-czytelnosc.py (przed każdym commitem i w testach); przepis: AGENTS.md, §6 „Tekst w dwóch
językach”, opis: docs/komponenty/jezyki.md."""
import os
import re
import sys

KATALOG = "jezyki/angielski"
# Where the texts for the user are: these directories, and these shared files.
KATALOGI = ("src/gui", "src/przybornik", "src/logowanie", "src/ekran", "src/aplikacje")
PLIKI = ("src/strefa/ekran_startu.c", "src/wspolne/k1_inst_teksty.h", "src/wspolne/k1_mapa.c", "src/wspolne/k1_korektor.h", "src/wspolne/k1_korektor.c",
         "src/wspolne/k1_przestrzen.h", "src/wspolne/k1_przestrzen.c", "src/wspolne/k1_ogloszenie.h", "src/wspolne/k1_czas.c")
# Files with a few texts for the user among the names of devices and programs: only the marked ones are looked at.
TYLKO_OZNACZONE = ("src/wspolne/k1_dzwiek.c", "src/wspolne/k1_uslugi.c")
# Rows X(…) read by other scripts as they are: which fields (from 0) the user sees; (a, b): both joined with " · ".
TABELE_X = (
    ("src/wspolne/k1_uslugi.h", "K1_SYSTEM", (4,)),
    ("src/wspolne/k1_uslugi.h", "K1_APLIKACJE", (6, 7)),
    ("src/wspolne/k1_uslugi.h", "K1_ZGODY", (2,)),
    ("src/wspolne/k1_uslugi.h", "K1_STREFY", (5, 6, 13, 16, (16, 6), 20)),
    ("src/wspolne/k1_dokument.h", "K1_FOLDERY", (2,)),
    ("src/wspolne/k1_dokument.h", "K1_TYPY", (2,)),
    ("src/wspolne/k1_dokument.h", "K1_RODZINY", (2,)),
    ("src/wspolne/k1_dokument.h", "K1_POCHODZENIA", (2,)),
    ("src/wspolne/k1_czas.h", "K1_MIASTA", (1,)),
)
ZNACZNIKI = {"T", "TS", "TK"}
# Calls whose texts are not for the user: K1's log (always Polish), the ends of programs, names of the screen's description
# (tests only), comparisons, files.
NIE_DLA_UZYTKOWNIKA = re.compile(
    r"^(.*log.*|k1_koniec|k1_awaria|k1_el|k1_el_od_nowa|odrzuc|k1_klatka_w_usludze|_Static_assert|__attribute__|strcmp|strncmp"
    r"|strstr|memcmp|memcpy|strchr|strrchr|defined|syscall|open|openat|fopen|asm|k1_cmdline_\w+|perror|sscanf|koniec|k1_memfd_\w+"
    r"|pelny_koniec|zamknij|opis_rekord|kontekst_okienko|okienko_otworz|rozm_zmienione|zmienn[ae])$")
# A comment that lets a text stay as it is: in its line, or above a statement (a table, a function) — then all of it.
BEZ = re.compile(r"k1: (bez tłumaczenia|napis do logu|opis ekranu)")
# The same in both languages: units, names of products and standards.
WSPOLNE = set("""B KB MB GB TB KiB MiB GiB W Wh mWh mW V Hz kHz MHz GHz dB ms px min Mb kb OK Kons K1 KONS Wi Fi WiFi USB UEFI BIOS TPM
 NTFS FAT exFAT Windows Linux macOS BitLocker Secure Boot Discord Discorda Spotify Firefox GitHub Intel AMD NVIDIA Radeon GeForce Esc Enter Tab Shift
 Ctrl Alt Del Backspace Delete Home End PDF PNG JPG JPEG GIF BMP TXT MP FLAC WAV Ogg Vorbis IPv DHCP DNS WPA PSK SAE SSID
 IBM Plex Sans Serif Mono CPU GPU RAM SSD HDD NVMe KVM x86 fps CSV M L R T AZERTY QWERTY MAC HDR UTC Raptor Bridge Spatial Audio
 github com https www releases Centrino Advanced Ultimate Realtek Qualcomm Atheros MediaTek Broadcom Virtio virtio PCnet FAST III QEMU Standard VGA
 Gigabit Ethernet Fast Wireless Network Graphics PRO RTL QCA AX xE BE CE MT LM VM EM TM tm VMware VMXNET amdgpu MC MR
 xz iso usb img""".split())
NAZWA = re.compile(r"^[kK]1-[\w.-]+$") # a name of ours: a log tag, a memfd
SPEC = re.compile(r"%[-+ #0]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(hh|h|ll|l|z|j|t)?([a-zA-Z%])")
LITERA = re.compile(r'"((?:[^"\\\n]|\\.)*)"')


class Tekst:
    """One text of the source: file, line, its C form (adjacent literals joined), its context, how it is marked."""

    def __init__(self, plik, wiersz, tekst, kontekst, znacznik, wywolania, bez):
        self.plik, self.wiersz, self.tekst, self.kontekst = plik, wiersz, tekst, kontekst
        self.znacznik, self.wywolania, self.bez = znacznik, wywolania, bez

    def klucz(self):
        return (self.kontekst, self.tekst)


def zetony(z):
    """(kind, text, position) of a C source: 'id', 'str', 'znak', 'kom' (a comment); directives #include are skipped."""
    i, n = 0, len(z)
    while i < n:
        c = z[i]
        if z.startswith("/*", i):
            k = z.find("*/", i)
            k = n if k < 0 else k + 2
            yield "kom", z[i:k], i
            i = k
        elif z.startswith("//", i):
            k = z.find("\n", i)
            k = n if k < 0 else k
            yield "kom", z[i:k], i
            i = k
        elif c == '"':
            m = LITERA.match(z, i)
            if m is None:
                raise ValueError(f"niezamknięty napis na pozycji {i}")
            yield "str", m.group(1), i
            i = m.end()
        elif c == "'":
            k = i + 1
            while z[k] != "'":
                k += 2 if z[k] == "\\" else 1
            i = k + 1
        elif c == "#" and re.match(r"#\s*include", z[i:i + 20]):
            i = z.find("\n", i)
            i = n if i < 0 else i
        elif c.isalpha() or c == "_":
            m = re.compile(r"\w+").match(z, i)
            yield "id", m.group(0), i
            i = m.end()
        else:
            if not c.isspace():
                yield "znak", c, i
            i += 1


def wiersze_bez(z, wszystkie):
    """The lines a comment BEZ lets be: its own, or — a comment alone in its lines — the statement (table, function) below."""
    bez = set()
    for nr, (rodzaj, t, poz) in enumerate(wszystkie):
        if rodzaj != "kom" or not BEZ.search(t):
            continue
        pierwszy = z.count("\n", 0, poz) + 1
        ostatni = pierwszy + t.count("\n")
        if not z[z.rfind("\n", 0, poz) + 1:poz].strip():
            glebokosc = 0
            for j in range(nr + 1, len(wszystkie)):
                r2, t2, poz2 = wszystkie[j]
                if r2 != "znak":
                    continue
                glebokosc += (t2 in "([{") - (t2 in ")]}")
                dalej = [x[1] for x in wszystkie[j + 1:j + 3]] # "struct { … } name[]" goes on
                if glebokosc < 0 or (glebokosc == 0 and (t2 == ";" or (t2 == "}" and dalej[1:] not in (["["], ["="])))):
                    ostatni = z.count("\n", 0, poz2) + 1
                    break
        bez.update(range(pierwszy, ostatni + 1))
    return bez


def teksty_pliku(plik, z):
    """Every literal of a source file as a Tekst (joined with the ones right after it)."""
    wynik, stos, poprzedni = [], [], None
    wszystkie = list(zetony(z))
    bez = wiersze_bez(z, wszystkie)
    lista = [t for t in wszystkie if t[0] != "kom"]
    i = 0
    while i < len(lista):
        rodzaj, t, poz = lista[i]
        if rodzaj == "znak" and t in "([{":
            nazwa = poprzedni[1] if t == "(" and poprzedni is not None and poprzedni[0] == "id" else ""
            stos.append([t, nazwa, []])
        elif rodzaj == "znak" and t in ")]}" and stos:
            stos.pop()
        elif rodzaj == "str":
            caly, j = t, i + 1
            while j < len(lista) and lista[j][0] == "str":
                caly += lista[j][1]
                j += 1
            wiersz = z.count("\n", 0, poz) + 1
            zn = stos[-1][1] if stos and stos[-1][1] in ZNACZNIKI else ""
            kontekst = ""
            if zn:
                stos[-1][2].append(caly)
            if zn != "TK" or len(stos[-1][2]) == 2:
                if zn == "TK":
                    kontekst = stos[-1][2][0]
                w = Tekst(plik, wiersz, caly, kontekst, zn, [s[1] for s in stos if s[1]], wiersz in bez)
                w.poz, w.koniec = poz, lista[j - 1][2] + len(lista[j - 1][1]) + 2
                wynik.append(w)
            poprzedni = lista[j - 1]
            i = j
            continue
        poprzedni = lista[i]
        i += 1
    return wynik


def wiersze_x(z, makro):
    """The rows X(…) of `makro`: a list of (line, fields as they stand)."""
    m = re.search(r"^#define %s\(X\)(.*?)(?<!\\)$" % makro, z, re.S | re.M)
    if m is None:
        raise ValueError(f"nie ma tabeli {makro}")
    baza, blok = z.count("\n", 0, m.start(1)) + 1, m.group(1)
    blok = re.sub(r"/\*.*?\*/", lambda k: re.sub(r"[^\n]", " ", k.group(0)), blok, flags=re.S).replace("\\\n", " \n")
    wynik, i = [], 0
    while True:
        i = blok.find("X(", i)
        if i < 0:
            return wynik
        start, i, glebokosc, pole, pola = i, i + 2, 1, "", []
        while glebokosc:
            c = blok[i]
            if c == '"':
                l = LITERA.match(blok, i)
                pole += l.group(0)
                i = l.end()
                continue
            glebokosc += (c == "(") - (c == ")")
            if (c == "," and glebokosc == 1) or glebokosc == 0:
                pola.append(pole.strip())
                pole = ""
            else:
                pole += c
            i += 1
        wynik.append((baza + blok.count("\n", 0, start), pola))


def widoczny(t):
    """1: the text has a word of a language (not only units, names, %…); the short Polish ones count too ("%s z %s")."""
    if NAZWA.match(t):
        return False
    goly = re.sub(r"\\x[0-9a-fA-F]{2}|\\.", " ", SPEC.sub(" ", t))
    return any(s not in WSPOLNE for s in re.findall(r"[^\W\d_]{2,}", goly)) or re.search(r"(?<!\S)[aiouwz](?!\S)", goly) is not None


def czytaj(repo, wzgl):
    with open(os.path.join(repo, wzgl), encoding="utf-8") as f:
        return f.read()


def zrodla(repo):
    for k in KATALOGI:
        for d, pod, pliki in os.walk(os.path.join(repo, k)):
            pod.sort()
            for p in sorted(pliki):
                if p.endswith((".c", ".h")):
                    yield os.path.relpath(os.path.join(d, p), repo)
    yield from (p for p in PLIKI + TYLKO_OZNACZONE if os.path.exists(os.path.join(repo, p)))


def napis_pola(pola, nr):
    return "".join(m.group(1) for m in LITERA.finditer(pola[nr])) if nr < len(pola) else ""


def teksty(repo):
    """(texts with a mark or from the tables X, visible ones without a mark)."""
    dobre, bez_znacznika = [], []
    for p in zrodla(repo):
        for t in teksty_pliku(p, czytaj(repo, p)):
            if t.znacznik:
                dobre.append(t)
            elif p not in TYLKO_OZNACZONE and widoczny(t.tekst) and not t.bez and not any(NIE_DLA_UZYTKOWNIKA.match(w) for w in t.wywolania):
                bez_znacznika.append(t)
    for plik, makro, ktore in TABELE_X:
        for wiersz, pola in wiersze_x(czytaj(repo, plik), makro):
            for nr in ktore:
                czesci = [napis_pola(pola, n) for n in (nr if isinstance(nr, tuple) else (nr,))]
                napis = " · ".join(czesci) if all(czesci) else ""
                if napis:
                    dobre.append(Tekst(plik, wiersz, napis, "", "X", [], False))
    return dobre, bez_znacznika


WPIS = re.compile(r'^("(?:[^"\\]|\\.)*")\s*(?:\[([^\]]+)\])?\s*(?:=\s*("(?:[^"\\]|\\.)*")\s*)?$')


def tabele(repo, bledy):
    """{(context, Polish): (English, file, line)} of every table of jezyki/angielski/."""
    wynik = {}
    kat = os.path.join(repo, KATALOG)
    for p in sorted(os.listdir(kat)):
        if not p.endswith(".txt"):
            continue
        wzgl, czeka = f"{KATALOG}/{p}", None
        for nr, w in enumerate(czytaj(repo, wzgl).split("\n"), 1):
            w = w.rstrip()
            if not w or w.startswith("#"):
                continue
            m = re.match(r'^\s+=\s*("(?:[^"\\]|\\.)*")$', w)
            if m is not None and czeka is not None:
                klucz, ang, czeka = czeka, m.group(1), None
            else:
                m = WPIS.match(w)
                if m is None or czeka is not None:
                    bledy.append(f"{wzgl}:{nr}: niezrozumiały wiersz (\"polski\" = \"angielski\")")
                    czeka = None
                    continue
                klucz, ang = (m.group(2) or "", m.group(1)[1:-1]), m.group(3)
                if ang is None:
                    czeka = klucz
                    continue
            if klucz in wynik:
                bledy.append(f"{wzgl}:{nr}: „{klucz[1]}” jest już w {wynik[klucz][1]}:{wynik[klucz][2]}")
                continue
            wynik[klucz] = (ang[1:-1], wzgl, nr)
        if czeka is not None:
            bledy.append(f"{wzgl}: „{czeka[1]}” bez angielskiego na końcu pliku")
    return wynik


def spec(t):
    return [m.group(0) for m in SPEC.finditer(t) if m.group(2) != "%"]


def plik_dla(uzycia):
    """The table a missing text belongs to: its program's, or wspolne.txt when several programs have it."""
    def czesc(p):
        k = p.split("/")
        return k[2] if k[1] == "aplikacje" else "wspolne" if k[1] in ("wspolne", "przybornik") else k[1]
    czesci = {czesc(p) for p in uzycia}
    return f"{KATALOG}/{czesci.pop() if len(czesci) == 1 else 'wspolne'}.txt"


def zbierz(repo):
    """(errors, table, {key: files that use it}, missing keys)."""
    bledy = []
    tab = tabele(repo, bledy)
    dobre, bez_znacznika = teksty(repo)
    uzycia = {}
    for t in dobre:
        uzycia.setdefault(t.klucz(), []).append(t)
    for t in bez_znacznika:
        bledy.append(f"{t.plik}:{t.wiersz}: „{t.tekst[:60]}” widzi użytkownik, a nie ma go w T(…), TS(…) ani TK(…) (w logu "
                     "albo celowo po polsku: komentarz /* k1: bez tłumaczenia — powód */)")
    brakuje = [k for k in uzycia if k not in tab]
    for k in brakuje:
        t = uzycia[k][0]
        bledy.append(f"{t.plik}:{t.wiersz}: „{k[1][:60]}” nie ma angielskiego — dopisz do {plik_dla([u.plik for u in uzycia[k]])}")
    for (kontekst, pol), (ang, plik, nr) in tab.items():
        if (kontekst, pol) not in uzycia:
            bledy.append(f"{plik}:{nr}: „{pol[:60]}” nie ma już w kodzie — usuń wpis")
        if spec(pol) != spec(ang):
            bledy.append(f"{plik}:{nr}: „{pol[:60]}” — inne %…: {spec(pol)} i {spec(ang)}")
        if not ang.strip() and pol.strip():
            bledy.append(f"{plik}:{nr}: pusty angielski")
        if re.search(r"[—ąćęłńśźżĄĆĘŁŃŚŹŻ]", re.sub(r"Wejście|Dźwięk|Pośrednik|obrazów|pendrive'a|Sieć", "", ang)):
            bledy.append(f"{plik}:{nr}: w angielskim jest polska litera albo półpauza: „{ang[:60]}”")
    return bledy + kolumny(repo), tab, uzycia, brakuje


# A column of the system's tables the user reads (k1_uslugi.h): drawn only through k1_t — the table itself stays Polish.
KOLUMNA = re.compile(r"(?:\bz|k1_strefa\([^()]*(?:\([^()]*\))?[^()]*\))->(?:menu|opis|tytul|sesja)\b|\baplikacje\[[^\]]*\]\.(?:nazwa|opis)\b")


def kolumny(repo):
    """The columns that reach the screen without k1_t (0.28.0: the Start menu's descriptions stayed Polish)."""
    bledy = []
    for d in ("src/gui", "src/aplikacje", "src/ekran", "src/logowanie", "src/przybornik"):
        for kat, _, pliki in sorted(os.walk(os.path.join(repo, d))):
            for p in sorted(x for x in pliki if x.endswith(".c")):
                wzgl = os.path.relpath(os.path.join(kat, p), repo)
                for nr, w in enumerate(czytaj(repo, wzgl).split("\n"), 1):
                    bez_t = re.sub(r"\bk1_t(?:_nazwa)?\((?:[^()]|\([^()]*\))*\)", "", w)
                    if KOLUMNA.search(bez_t) and "k1_log(" not in w and not BEZ.search(w):
                        bledy.append(f"{wzgl}:{nr}: „{KOLUMNA.search(bez_t).group(0)}” rysowane po polsku — k1_t(…)")
    return bledy


def bajty(t):
    """The bytes of a C literal's inside."""
    znaki = {"n": "\n", "t": "\t", '"': '"', "\\": "\\", "'": "'", "0": "\0"}
    def zamien(m):
        if m.group(1) not in znaki:
            raise ValueError(f"nieznana sekwencja \\{m.group(1)} w „{t}”")
        return znaki[m.group(1)]
    return re.sub(r"\\(.)", zamien, t).encode("utf-8")


def skrot(kontekst, pol):
    """FNV-1a, 32 bits, as k1_jezyk.c counts it."""
    h = 2166136261
    for b in (kontekst.encode("utf-8") + b"\x04" if kontekst else b"") + bajty(pol):
        h = ((h ^ b) * 16777619) & 0xffffffff
    return h


def generuj(repo):
    bledy, tab, uzycia, _ = zbierz(repo)
    if bledy:
        return bledy
    wpisy = sorted((skrot(k, p), k, p, a) for (k, p), (a, _, _) in tab.items())
    for a, b in zip(wpisy, wpisy[1:]):
        if a[0] == b[0]:
            return [f"ten sam skrót: „{a[2]}” i „{b[2]}” — zmień jeden z tekstów albo dodaj kontekst"]
    print("/* Zrobione przez scripts/jezyki.py z tabel jezyki/angielski — nie zmieniać ręcznie. */")
    print('#include "k1_jezyk_dane.h"\n')
    print("const uint32_t k1_angielski_n = %du;" % len(wpisy))
    print("const struct k1_tekst_en k1_angielski[] = {")
    gdzie, teksty_en = 0, []
    for h, _, _, a in wpisy:
        print("    { 0x%08xu, %du }," % (h, gdzie))
        gdzie += len(bajty(a)) + 1
        teksty_en.append(a)
    print("};\nconst char k1_angielski_teksty[] =")
    for a in teksty_en:
        print('    "%s\\0"' % a.replace("??", "?\\?"))
    print("    ;")
    return []


def brakujace(repo):
    _, _, uzycia, brakuje = zbierz(repo)
    grupy = {}
    for k in brakuje:
        grupy.setdefault(plik_dla([u.plik for u in uzycia[k]]), []).append(k)
    for plik in sorted(grupy):
        print(f"# {plik}")
        for kontekst, pol in grupy[plik]:
            print('"%s"%s' % (pol, f" [{kontekst}]" if kontekst else ""))
        print()
    return []


def main():
    prace = {"sprawdz": lambda r: zbierz(r)[0], "generuj": generuj, "brakuje": brakujace}
    if len(sys.argv) not in (2, 3) or sys.argv[1] not in prace:
        sys.exit(__doc__)
    repo = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    bledy = prace[sys.argv[1]](repo)
    for b in bledy:
        print(b, file=sys.stderr)
    if sys.argv[1] == "sprawdz" and not bledy:
        print(f"języki: {len(zbierz(repo)[1])} tekstów po polsku i po angielsku")
    sys.exit(1 if bledy else 0)


if __name__ == "__main__":
    main()
