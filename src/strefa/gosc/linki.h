/* K1 gosc — the links an application opens (0.32.7, ADR 0133; linki.c, linki_adres.c). */
#ifndef K1_GOSC_LINKI_H
#define K1_GOSC_LINKI_H

#include <stdint.h>
#include <sys/types.h>

#define LINKI_KOLEJKA "/run/k1/link" /* the FIFO: one address a line, written by /usr/lib/k1/otworz-link (src/strefa/link) */
#define LINKI_UZYTKOWNIK 1001        /* the browser's user (the application's is SESJA_UZYTKOWNIK) */
#define LINKI_ADRES_MAKS 3900        /* a line fits in one write to a FIFO (PIPE_BUF) */
#define LINKI_KAT "/usr/lib/k1/linki" /* what tells the application's libraries that links open with otworz-link */

/* linki.c — the browser of the application's links: one at a time, a profile that lives as long as it */
int linki_start(void);         /* before the application: the FIFO's descriptor for the session's loop, -1: no browser */
void linki_czytaj(int fd);     /* the FIFO has something: the browser with that address (one that runs ends first) */
int linki_zakonczona(pid_t p); /* a process ended: 1 — it was this browser (the next address waiting opens) */
int linki_za_ms(void);         /* when linki_krok has something to do: in so many ms, -1: not until something happens */
void linki_krok(void);         /* the application has its answer: the browser closes after LINKI_POWROT_MS */

/* linki_adres.c — pure (host test: test_linki) */
int linki_adres_dobry(const char *a);  /* 1: https, only printable characters, not too long */
int linki_adres_portu(const char *a);  /* the port of the application's own server on 127.0.0.1 named in the address (a
                                        * login's redirect_uri: "…127.0.0.1%3A4381%2Flogin"), 0: none */
/* The connections with 127.0.0.1:port in the text of /proc/net/tcp, open and just ended: the ports of their other ends (one
 * may be there twice), at most maks */
int linki_polaczenia(const char *tcp, int port, uint16_t *klienci, int maks);

#endif
