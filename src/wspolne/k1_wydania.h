/* K1 — where K1's releases are: the one place of the repository's address in the code (0.19.0, ADR 0085). The download
 * zone (src/strefa/gosc/pobieranie.c) asks the sources in this order for every file — the announcement, a package, the
 * Sklep's catalog, an application's image — and takes the first one that has it: a source without the file (an HTTP
 * error: curl's code 22, nothing written) passes the question on to the next; once one has a file, the ones after it
 * are not asked. What K1 trusts is never the source but the signature of the release key — the writing program checks
 * it, the freshness and the version (ADR 0046, 0056).
 * 0.19.0 was the bridge; from 0.19.1 K1 is released only from Kons-K1-Sovereign, and from 0.20.0 (ADR 0087) K1 asks
 * nothing of the old repository (Kons-OS): one source. The loop over the sources stays (a second one is one line).
 * The test of updates and of the Sklep: one pretend repository on the test server (scripts/test-aktualizacja-siec.sh,
 * test-sklep.sh) — every question outside it fails the test. Every address ends with '/'; what follows is "latest/download/<file>" or "download/k1-v<w>/<file>". */
#ifndef K1_WYDANIA_H
#define K1_WYDANIA_H

#define K1_WYDANIA(X)                                                                                                 \
    X("https://github.com/Conrad3k/Kons-K1-Sovereign/releases/") /* the repository of K1 (from 0.19.1) */
#define K1_WYDANIA_TESTU(X) X("https://10.0.2.2:8443/k1/") /* as many pretend repositories as K1 has sources */
#define K1_WYDANIA_ADRES_MAKS 64 /* the longest address above, with room */
/* 0.22.0 step 4 (ADR 0090 pkt 7, 8): where the announcement and the Sklep's catalog of an update branch are — the Main
 * branch: the newest release ("latest", never a prerelease); the Beta branch: the one prerelease that keeps its name,
 * k1-galaz-beta (letters, digits and '-': lacznik_cel_dobry). `plik` a string literal. */
#define K1_GALAZ_GLOWNA 0
#define K1_GALAZ_BETA 1
#ifndef K1_GALAZ_BUDOWY /* the branch this K1 was built for (Makefile, from K1_GALAZ — ADR 0090 pkt 6) */
#define K1_GALAZ_BUDOWY K1_GALAZ_GLOWNA
#endif
#if K1_GALAZ_BUDOWY == K1_GALAZ_BETA
#define K1_WERSJA_BETA_DOP " BETA"
#else
#define K1_WERSJA_BETA_DOP ""
#endif
#define K1_WERSJA_PELNA K1_WERSJA K1_WERSJA_BETA_DOP /* 0.22.0 step 5 (ADR 0090 pkt 1): "0.22.3 BETA" on Beta builds */
#define K1_GALAZ_BETA_WYDANIE "k1-galaz-beta"
#define K1_GALAZ_CEL(beta, plik) ((beta) ? "download/" K1_GALAZ_BETA_WYDANIE "/" plik : "latest/download/" plik)

#endif
