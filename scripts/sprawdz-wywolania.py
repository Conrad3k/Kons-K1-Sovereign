#!/usr/bin/env python3
"""K1 — listy wywołań jądra nadzorcy i PID 1 zgodne z programami (0.29.5, ADR 0112).

Klatka nadzorcy (src/nadzorca/wywolania.h) i PID 1 (src/init/wywolania.h) wpuszczają tylko wymienione wywołania jądra
i numery ioctl; wywołanie, którego tam brakuje, kończy nadzorcę, a z nim cały system — czasem dopiero na prawdziwym
sprzęcie. Dlatego przy każdej budowie ten skrypt czyta z gotowych programów (objdump, wersja z symbolami) wszystkie miejsca,
które wołają jądro, i porównuje ich numery z listami. Błąd: numer w programie spoza listy, numer na liście, którego
program nie ma, i miejsce, z którego numeru nie da się odczytać.

0.31.0 (ADR 0122): nadzorca nie czyta sam danych, których K1 nie wytworzył — robi to za niego zwiadowca w klatce. Skrypt pilnuje
też tego: żadna funkcja nadzorcy nie woła czytników z OBCE_DANE.

Użycie: sprawdz-wywolania.py WYPISZ KATALOG   (WYPISZ: build/obj/wypisz_wywolania, KATALOG: z plikami <program>-symbole)"""

import os
import re
import subprocess
import sys

# musl's functions that take the number of the call as their first argument, and what they call themselves
PRZEZ = {"syscall", "__syscall_cp", "__syscall_cp_c", "__syscall_cp_asm", "sccp"}
# musl's setresuid and setresgid leave the number in memory for this one function
Z_PAMIECI = {"do_setxid": frozenset([117, 119])}
STARE = {"a": "ax", "b": "bx", "c": "cx", "d": "dx", "si": "si", "di": "di", "bp": "bp", "sp": "sp"}
CALE = {}  # the name of a register, or of its low half → the whole register; any other part of it → (register, None)
for krotki, n in STARE.items():
    CALE["r" + n] = CALE["e" + n] = "r" + n
    CALE[n] = CALE[krotki + "l"] = ("r" + n, None)
    if len(krotki) == 1:
        CALE[krotki + "h"] = ("r" + n, None)
for i in range(8, 16):
    CALE[f"r{i}"] = CALE[f"r{i}d"] = f"r{i}"
    CALE[f"r{i}w"] = CALE[f"r{i}b"] = (f"r{i}", None)
PO_WYWOLANIU = ("rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11")  # what a function may change
# the readers of data K1 did not make (0.31.0, ADR 0122) — only zwiadowca, siec and the writing program call them
OBCE_DANE = {"nadzorca": frozenset(["k1_efi_czytaj", "k1_uklad_czytaj", "k1_grubenv_czytaj", "k1_manifest_czytaj",
                                    "k1_manifest_sprawdz_podpis",
                                    "k1_gpt_powieksz", "k1_plyta_czytaj", "k1_gpt_czytaj", "k1_efi_wpis_czytaj", "k1_wifi_z_jadra",
                                    "k1_wifi_opis_czytaj", "k1_wolumin_otworz", "k1_fat_otworz"])}
NAJWIECEJ = 8  # different constants kept for one register at one place


def funkcje(plik):
    """(name, [(address, mnemonic, operands)]) for every function of the program."""
    kod = subprocess.run(["objdump", "-d", "--no-show-raw-insn", plik], check=True, capture_output=True, text=True).stdout
    nazwa, lista = None, []
    for w in kod.split("\n"):
        m = re.match(r"^[0-9a-f]+ <(.+)>:$", w)
        if m:
            if nazwa:
                yield nazwa, lista
            nazwa, lista = m.group(1), []
            continue
        m = re.match(r"^\s+([0-9a-f]+):\s+(?:notrack |bnd |lock |rep |repz )*(\S+)\s*(.*)$", w)
        if m and nazwa:
            lista.append((int(m.group(1), 16), m.group(2), m.group(3).split(" #")[0].strip()))
    if nazwa:
        yield nazwa, lista


def krok(stan, op, arg):
    """`stan` (register → its possible constants; not in it: anything) after one instruction."""
    if op.startswith("call"):
        for r in PO_WYWOLANIU:
            stan.pop(r, None)
        return
    if op == "syscall":
        for r in ("rax", "rcx", "r11"):
            stan.pop(r, None)
        return
    if op.startswith(("cmp", "test", "j", "push", "nop", "bt")) and not op.startswith(("btc", "btr", "bts")):
        return
    if op.startswith(("cqto", "cltd", "cltq", "cwtl", "mul", "imul", "div", "idiv", "cpuid", "rdtsc", "xchg", "cmpxchg", "xadd")):
        stan.pop("rax", None)
        stan.pop("rdx", None)
    zrodlo, _, cel = arg.rpartition(",")
    if not cel.startswith("%"):
        return
    rej = CALE.get(cel[1:])
    if op.startswith(("xchg", "xadd")) and zrodlo.startswith("%"):
        r = CALE.get(zrodlo[1:])
        stan.pop(r[0] if isinstance(r, tuple) else r, None)
    if rej is None:
        return
    if isinstance(rej, tuple):
        stan.pop(rej[0], None)
        return
    stare, nowe = stan.pop(rej, None), None
    z = CALE.get(zrodlo[1:]) if zrodlo.startswith("%") else None
    if zrodlo.startswith("$") and op.startswith("mov"):
        nowe = frozenset([int(zrodlo[1:], 16) & 0xFFFFFFFF])
    elif op == "xor" and zrodlo == cel:
        nowe = frozenset([0])
    elif op in ("mov", "movslq", "movl", "movq") and isinstance(z, str):
        nowe = stare if z == rej else stan.get(z)
    elif op.startswith("cmov") and isinstance(z, str) and stare is not None and stan.get(z) is not None:
        nowe = stare | stan[z]
    if nowe is not None and len(nowe) <= NAJWIECEJ:
        stan[rej] = nowe


def stany(lista):
    """The possible constants of the registers before every instruction of a function, over all its paths: a place where
    two paths meet has the constants of both; one no known jump leads to (a table of jumps) starts with nothing known. The
    padding between them is no path."""
    gdzie = {a: i for i, (a, _, _) in enumerate(lista)}
    przed = [None] * len(lista)
    for start in range(len(lista)):
        if przed[start] is not None or lista[start][1].startswith(("nop", "cs", "data16", "xchg")):
            continue
        przed[start] = {}
        praca = [start]
        while praca:
            i = praca.pop()
            _, op, arg = lista[i]
            po = dict(przed[i])
            krok(po, op, arg)
            dalej = []
            if op.startswith("j"):
                m = re.match(r"^([0-9a-f]+)\b", arg)
                if m and int(m.group(1), 16) in gdzie:
                    dalej.append(gdzie[int(m.group(1), 16)])
            if op not in ("jmp", "ret", "hlt", "ud2") and i + 1 < len(lista):
                dalej.append(i + 1)
            for d in dalej:
                if przed[d] is None:
                    przed[d] = dict(po)
                    praca.append(d)
                    continue
                razem = {r: przed[d][r] | po[r] for r in przed[d] if r in po and len(przed[d][r] | po[r]) <= NAJWIECEJ}
                if razem != przed[d]:
                    przed[d] = razem
                    praca.append(d)
    return przed


def przeczytaj(plik):
    """The system calls and the ioctl numbers of the program: {number: functions}, {number: functions}, [unreadable]."""
    wywolania, ioctle, nieznane = {}, {}, []
    for nazwa, lista in funkcje(plik):
        if nazwa in PRZEZ or not any(op == "syscall" or "<ioctl>" in arg or any(f"<{p}>" in arg for p in PRZEZ)
                                     for _, op, arg in lista):
            continue
        for (_, op, arg), stan in zip(lista, stany(lista)):
            if stan is None:
                continue
            m = re.search(r"<([^>+]+)>$", arg)
            cel = m.group(1) if m and op in ("call", "jmp") else None
            if op != "syscall" and cel not in PRZEZ and cel != "ioctl":
                continue
            numery = stan.get("rax" if op == "syscall" else "rsi" if cel == "ioctl" else "rdi")
            if numery is None and op == "syscall":
                numery = Z_PAMIECI.get(nazwa)
            if numery is None:
                nieznane.append(f"{nazwa}: {cel or op}")
            for n in numery or ():
                (ioctle if cel == "ioctl" else wywolania).setdefault(n, set()).add(nazwa)
    return wywolania, ioctle, nieznane


def obce_dane(plik, czytniki):
    """The functions of the program that call (or take the address of) one of `czytniki`, besides the readers themselves."""
    return sorted({f"{nazwa} → {m}" for nazwa, lista in funkcje(plik) if nazwa not in czytniki
                   for _, _, arg in lista for m in re.findall(r"<([^>+]+)>", arg) if m in czytniki})


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    listy = {}
    for w in subprocess.run([sys.argv[1]], check=True, capture_output=True, text=True).stdout.split("\n"):
        if w:
            program, rodzaj, numer = w.split()
            listy.setdefault(program, {}).setdefault(rodzaj, set()).add(int(numer))
    bledy = 0
    for program, l in sorted(listy.items()):
        ma, ioctle, nieznane = przeczytaj(os.path.join(sys.argv[2], program + "-symbole"))
        baza, wlasne = l["baza"], l.get("wywolanie", set()) | l.get("warunek", set())
        poza = l.get("przed", set()) | l.get("nigdy", set())
        for m in nieznane:
            print(f"  {program}: nie da się odczytać numeru wywołania ({m})")
        for n in sorted(set(ma) - baza - wlasne - poza):
            print(f"  {program}: wywołania {n} ({', '.join(sorted(ma[n]))}) nie ma na liście")
        for n in sorted((wlasne | poza) - set(ma)):
            print(f"  {program}: wywołanie {n} jest na liście, a program go nie ma (usuń je z listy)")
        for n in sorted(set(ioctle) - l.get("ioctl", set())):
            print(f"  {program}: ioctl {n:#010x} ({', '.join(sorted(ioctle[n]))}) nie ma na liście")
        for n in sorted(l.get("ioctl", set()) - set(ioctle)):
            print(f"  {program}: ioctl {n:#010x} jest na liście, a program go nie ma (usuń go z listy)")
        zle = len(nieznane) + len(set(ma) - baza - wlasne - poza) + len((wlasne | poza) - set(ma)) + \
            len(set(ioctle) ^ l.get("ioctl", set()))
        for m in obce_dane(os.path.join(sys.argv[2], program + "-symbole"), OBCE_DANE.get(program, frozenset())):
            print(f"  {program}: sam czyta obce dane ({m}) — to robota zwiadowcy (ADR 0122)")
            zle += 1
        bledy += zle
        if not zle:
            print(f"  {program}: OK ({len(wlasne)} wywołań własnych i {len(l.get('ioctl', ()))} ioctl na liście)")
    if bledy:
        sys.exit("[k1] BŁĄD: listy wywołań jądra niezgodne z programami")


if __name__ == "__main__":
    main()
