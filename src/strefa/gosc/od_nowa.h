/* K1 gosc — a program that starts itself again (od_nowa.c). */
#ifndef K1_GOSC_OD_NOWA_H
#define K1_GOSC_OD_NOWA_H

#include <stddef.h>
#include <sys/types.h>

/* 1: a process with this executable (the target of /proc/<pid>/exe) and this command line (/proc/<pid>/cmdline, `n`
 * bytes, the arguments ended with NUL) is a new main process of the program installed under `dom` — not one of its
 * helpers. Pure. */
int od_nowa_glowny(const char *dom, const char *exe, const char *cmdline, size_t n);

/* After the end of the session's program: the new main process it left behind, or 0. */
pid_t od_nowa_szukaj(void);

/* That process and its group ended and reaped. */
void od_nowa_zakoncz(pid_t p);

#endif
