#!/usr/bin/env python3
"""Kons K1 — the probe of K1's key for Secure Boot (0.29.0, ADR 0108): the smallest EFI program there is, 1 KiB, whose
entry returns at once ("xor eax, eax; ret"). scripts/zbuduj-k1efi.sh signs it with the same key as k1.efi. GRUB asks shim
to load it (grub_klucz in scripts/wspolne.sh): refused means that this computer does not know K1's key yet — a damaged
system is another matter and still gets its own message. The same bytes in every build.
    probka_klucza.py PLIK"""
import struct
import sys

SEKTOR = 0x200


def program():
    kod = b"\x31\xc0\xc3".ljust(SEKTOR, b"\0")
    dos = b"MZ" + b"\0" * 58 + struct.pack("<I", 0x40)
    # COFF: x86-64, one section, 240 bytes of the optional header, an executable that can be loaded above 2 GiB
    coff = b"PE\0\0" + struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 240, 0x22)
    # PE32+: the entry and the code at 0x1000, pages of 4 KiB, the file in sectors of 512 B, two pages of memory, the
    # subsystem "EFI application" (10), 16 empty data directories (sbsign fills in the certificate one)
    opt = struct.pack("<HBBIIIIIQIIHHHHHHIIIIHHQQQQII", 0x20B, 0, 0, SEKTOR, 0, 0, 0x1000, 0x1000, 0, 0x1000, SEKTOR,
                      0, 0, 0, 0, 0, 0, 0, 0x2000, SEKTOR, 0, 10, 0, 0, 0, 0, 0, 0, 16) + b"\0" * (16 * 8)
    sekcja = b".text\0\0\0" + struct.pack("<IIIIIIHHI", 3, 0x1000, SEKTOR, SEKTOR, 0, 0, 0, 0, 0x60000020)
    naglowek = dos + coff + opt + sekcja
    assert len(naglowek) <= SEKTOR
    return naglowek.ljust(SEKTOR, b"\0") + kod


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as f:
        f.write(program())
