/* K1 — how a program in a zone shows a notification of K1 (0.32.0, ADR 0128): our libnotify.so.4 (src/strefa/powiad/)
 * connects to this socket (AF_UNIX, SOCK_SEQPACKET; gosc makes it, the agent listens) and stays connected. A message: a
 * byte, the program's own number of the notification (32 bits, the machine's order), and with POWIAD_G_NOWE its title, a
 * NUL and its text (UTF-8 as the program has it; the agent makes a text of K1 of it). Both ends run in the zone: K1
 * believes neither. */
#ifndef K1_POWIAD_GNIAZDO_H
#define K1_POWIAD_GNIAZDO_H

#ifndef POWIAD_GNIAZDO /* a host test has its own */
#define POWIAD_GNIAZDO "/run/k1/powiadomienia"
#endif
#define POWIAD_G_NOWE 'n'     /* the program: show it (again under the same number: instead of the one before) */
#define POWIAD_G_KONIEC 'z'   /* the program: take it back; the agent: it is over (closed, or never shown) */
#define POWIAD_G_KLIK 'k'     /* the agent: the user clicked it — and it is over */
#define POWIAD_G_NAGLOWEK 5
#define POWIAD_G_MAKS 4096    /* the longest message */

#endif
