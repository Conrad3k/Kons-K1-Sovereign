#!/bin/sh
# Usługi systemu K1: nazwy programów z K1_SYSTEM (src/wspolne/k1_uslugi.h — jedyna lista), po jednej w wierszu.
# Używają: Makefile (programy do zbudowania), scripts/zbuduj-obraz.sh (pliki w /rdzen/system).
# Wiersz, którego skrypt nie rozumie, to błąd (kod 1), nigdy program pominięty po cichu w obrazie.
exec awk '
    /^#define K1_SYSTEM\(X\)/ { w = 1; next }
    w && /^$/ { w = 0 }
    w && /^    X\(/ {
        if (match($0, /^    X\([A-Z_0-9]+, *[A-Z_0-9]+, *[0-9]+, *"[a-z_0-9]+"/)) {
            split(substr($0, RSTART, RLENGTH), pola, "\"")
            print pola[2]
            n++
        } else {
            print "uslugi-systemu.sh: niezrozumiały wiersz K1_SYSTEM: " $0 > "/dev/stderr"
            zle = 1
        }
    }
    END { exit (zle || !n) ? 1 : 0 }
' "$(dirname "$0")/../src/wspolne/k1_uslugi.h"
