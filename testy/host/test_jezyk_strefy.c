/* K1 — host test of K1's language in a session (0.28.0, ADR 0103; src/strefa/gosc/jezyk.c) on real folders: the session's
 * folders in both languages, a folder of the other language renamed with its files — there and back; NEGATIVE: both
 * folders with files — nothing moved, nothing lost; no folder at all — nothing made by the renaming. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "gosc.h"
#include "k1_test_host.h"

static char dom[256];

/* --- what jezyk.c takes from the rest of gosc --- */
void loguj(const char *fmt, ...)
{
    (void)fmt;
}

int sesja_z_linii(const char *opcja) /* the kernel's command line " … k1.jezyk=en" */
{
    return strcmp(opcja, " k1.jezyk=en") == 0;
}

int sesja_katalog(const char *sciezka)
{
    (void)sciezka;
    return 0;
}

/* --- the test --- */
static const char *s(const char *nazwa)
{
    static char b[4][400];
    static int i;
    i = (i + 1) % 4;
    snprintf(b[i], sizeof b[i], "%s/%s", dom, nazwa);
    return b[i];
}

static void plik(const char *nazwa)
{
    FILE *f = fopen(s(nazwa), "w");
    EXPECT(f != NULL);
    if (f != NULL)
        fclose(f);
}

static int jest(const char *nazwa)
{
    return access(s(nazwa), F_OK) == 0;
}

int main(void)
{
    char szablon[] = "/tmp/k1-jezyk-XXXXXX";
    EXPECT(mkdtemp(szablon) != NULL);
    snprintf(dom, sizeof dom, "%s", szablon);
    EXPECT(sesja_angielski() == 1);
    EXPECT(strcmp(sesja_folder(SESJA_POBRANE), "/home/k1/Downloads") == 0);
    EXPECT(strcmp(sesja_folder(SESJA_Z_K1), "/home/k1/From K1") == 0);
    /* the first start: no folder of either language */
    EXPECT(jezyk_przenies(dom, SESJA_POBRANE, 1) == 0 && !jest("Downloads") && !jest("Pobrane"));
    /* a session in Polish, then K1 in English, then in Polish again: the files go along */
    EXPECT(mkdir(s("Pobrane"), 0700) == 0 && mkdir(s("Z K1"), 0700) == 0);
    plik("Pobrane/raport.pdf");
    plik("Z K1/list.txt");
    EXPECT(jezyk_przenies(dom, SESJA_POBRANE, 1) == 1 && jest("Downloads/raport.pdf") && !jest("Pobrane"));
    EXPECT(jezyk_przenies(dom, SESJA_Z_K1, 1) == 1 && jest("From K1/list.txt") && !jest("Z K1"));
    EXPECT(jezyk_przenies(dom, SESJA_POBRANE, 1) == 0 && jest("Downloads/raport.pdf")); /* nothing more to do */
    EXPECT(jezyk_przenies(dom, SESJA_POBRANE, 0) == 1 && jest("Pobrane/raport.pdf") && !jest("Downloads"));
    /* the other name is there and empty (made by hand): the renaming takes its place */
    EXPECT(mkdir(s("Downloads"), 0700) == 0);
    EXPECT(jezyk_przenies(dom, SESJA_POBRANE, 1) == 1 && jest("Downloads/raport.pdf") && !jest("Pobrane"));
    /* NEGATIVE: both have files — both stay */
    EXPECT(mkdir(s("Pobrane"), 0700) == 0);
    plik("Pobrane/drugi.pdf");
    EXPECT(jezyk_przenies(dom, SESJA_POBRANE, 1) == 0 && jest("Downloads/raport.pdf") && jest("Pobrane/drugi.pdf"));
    unlink(s("Pobrane/drugi.pdf"));
    unlink(s("Downloads/raport.pdf"));
    unlink(s("From K1/list.txt"));
    rmdir(s("Pobrane"));
    rmdir(s("Downloads"));
    rmdir(s("From K1"));
    EXPECT(rmdir(dom) == 0);
    return K1_TEST_KONIEC("test_jezyk_strefy");
}
