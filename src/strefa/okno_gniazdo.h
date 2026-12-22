/* K1 — how a program in a zone asks for K1's window of files (0.28.5, ADR 0105): our GTK module (src/strefa/modul/)
 * connects to this socket (AF_UNIX, SOCK_SEQPACKET; gosc makes it, the agent listens) and sends one message: a byte
 * OKNO_OTWORZ or OKNO_ZAPISZ and the name the program would save under (UTF-8, no NUL, 1–255 B; none when it opens). One
 * answer: OKNO_SCIEZKA and a path, OKNO_ANULUJ, or OKNO_WLASNE: the program shows its own window — so does it when there
 * is no socket, or it closes. Both ends run in the zone: K1 believes neither. */
#ifndef K1_OKNO_GNIAZDO_H
#define K1_OKNO_GNIAZDO_H

#ifndef OKNO_GNIAZDO /* a host test has its own */
#define OKNO_GNIAZDO "/run/k1/okno-plikow"
#endif
#define OKNO_OTWORZ 'o'
#define OKNO_ZAPISZ 'z'
#define OKNO_SCIEZKA 'p'
#define OKNO_ANULUJ 'a'
#define OKNO_WLASNE 'g'
#define OKNO_SCIEZKA_MAKS 1024 /* with its end */

#endif
