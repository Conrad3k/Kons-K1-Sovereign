/* K1 — where K1's releases are: the one place of the repository's address in the code (0.19.0, ADR 0085). The download
 * zone (src/strefa/gosc/pobieranie.c) asks the sources in this order for every file — the announcement, a package, the
 * Sklep's catalog, an application's image — and takes the first one that has it: a source without the file (an HTTP
 * error: curl's code 22, nothing written) passes the question on to the next. The first source is the current
 * repository and has the greater power: once it has a file, the older one is not asked. What K1 trusts is never the
 * source but the signature of the release key — both repositories' releases are signed with the same key, and the
 * writing program checks it, the freshness and the version (ADR 0046, 0056).
 * 0.19.0 was the bridge; from 0.19.1 K1 is released only from Kons-K1-Sovereign. The old Kons-OS stays second, for the
 * releases up to 0.19.0 that K1 in use may still point at (an application's image named by an older catalog).
 * The test of updates and of the Sklep: two pretend repositories on the test server (scripts/test-aktualizacja-siec.sh,
 * test-sklep.sh). Every address ends with '/'; what follows is "latest/download/<file>" or "download/k1-v<w>/<file>". */
#ifndef K1_WYDANIA_H
#define K1_WYDANIA_H

#define K1_WYDANIA(X)                                                                                                 \
    X("https://github.com/Conrad3k/Kons-K1-Sovereign/releases/") /* the current repository (from 0.19.1) */           \
    X("https://github.com/Conrad3k/Kons-OS/releases/")           /* the old one: releases up to 0.19.0 */
#define K1_WYDANIA_TESTU(X) X("https://10.0.2.2:8443/nowe/") X("https://10.0.2.2:8443/stare/")
#define K1_WYDANIA_ADRES_MAKS 64 /* the longest address above, with room */

#endif
