/* K1 nadzorca — the channels it gives services and applications: one name each (0.9.0 step 1). The rows of K1_SYSTEM
 * and K1_APLIKACJE (k1_uslugi.h) list them by these names, in the order of the descriptors the program gets; uslugi.c
 * opens them when it starts the program (otworz_kanal) and closes our ends when it ends.
 * { kind, our end, forget what was sent on the previous channel } — struct kanal,
 * nadzorca.h. A new channel: one line here; our end lives in the module that serves it. */
#ifndef K1_NADZORCA_KANALY_H
#define K1_NADZORCA_KANALY_H

#include "nadzorca.h"

#define KANAL_WEJSC { KN_WEJSCIA, NULL, NULL } /* wejscie: the input devices, one fd each (always last) */
#define KANAL_SKARBCA { KN_SKARB, NULL, NULL } /* to skarbiec, the program's profile as the owner of its data */
#define KANAL_PULPITU { KN_OD, &gui_kanal, NULL }                         /* gui: its requests (URUCHOM, WYLACZ) */
#define KANAL_BATERII { KN_DO, &bateria_kanal, bateria_nowy_kanal }       /* gui: the battery and all it shows */
/* 0.29.0 (ADR 0109): the password screen has two of its own — after sleep it runs while gui does (haslo_ekran.c) */
#define KANAL_HASLA { KN_OD, &haslo_kanal, NULL }                         /* its requests: power off, sleep, the rescue */
#define KANAL_STANU_HASLA { KN_DO, &haslo_stan, haslo_nowy_kanal }        /* the battery, whether K1 can sleep */
#define KANAL_PLIKU { KN_PLIK, NULL, NULL } /* an application: a file to open (Pliki: a place; plik_kanal[apl]) */
/* Ustawienia: battery state, history, the network; since 0.9.1 also its requests (Wi-Fi on/off, a look; wifi.c) */
#define KANAL_USTAWIEN { KN_OD, &ustaw_kanal, ustawienia_nowy_kanal }
#define KANAL_ZASOBOW { KN_DO, &zasoby_kanal, zasoby_nowy_kanal }        /* Zasoby: the statistics */
#define KANAL_INSTALACJI { KN_OD, &inst_kanal, inst_nowy_kanal }        /* Instalator: disks, progress */
/* 0.10.5 step 1: Ustawienia → Aktualizacje — the same INST_* as Instalator, only an update (instalacja.c) */
#define KANAL_AKTUALIZACJI { KN_OD, &akt_kanal, akt_nowy_kanal }
#define KANAL_PENDRIVE { KN_OD, &pen_kanal, pendrive_nowy_kanal } /* Pliki: the USB stick, a picture decoder */
#define KANAL_DEKODERA { KN_OD, &podglad_kanal, NULL } /* Podgląd: a picture decoder (dekoder.c; Podgląd only) */
#define KANAL_SIECI { KN_OD, &siec_kanal, siec_nowy_kanal } /* siec: the card with a cable, its address (siec.c) */
/* 0.9.1 step 2: Ustawienia → siec straight (a Wi-Fi password never passes through us; wifi_polacz.c) */
#define KANAL_DO_SIECI { KN_SIEC, NULL, NULL }
/* 0.12.0 step 1: the sound service — the card's nodes, its clients' channels (dzwiek.c); 0.18.1: also its request for
 * the card's PCM nodes again (DZWIEK_OBUDZ — it closes them while nothing plays, so that the codec can sleep) */
#define KANAL_DZWIEKU { KN_OD, &dzwiek_kanal, dzwiek_nowy_kanal }
/* 0.31.5 (ADR 0127): the Bluetooth service — the kernel's sockets, /dev/uhid, its clients' channels (bluetooth.c) */
#define KANAL_BLUETOOTH { KN_OD, &bt_kanal, bt_nowy_kanal }
/* 0.14.0 step 2a: the Sklep window — the applications' states in, install and remove out (sklep_okno.c) */
#define KANAL_SKLEPU { KN_OD, &sklep_kanal, sklep_nowy_kanal }
/* 0.17.5 (ADR 0084): Muzyka — a music decoder on request, the channel to the sound service (muzyka.c, dzwiek.c) */
#define KANAL_MUZYKI { KN_OD, &muzyka_kanal, muzyka_nowy_kanal }

#endif
