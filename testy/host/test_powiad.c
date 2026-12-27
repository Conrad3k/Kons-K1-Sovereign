/* K1 — host test of the text of a zone's notification (0.32.0, src/wspolne/k1_powiad.c): what passes, what is refused,
 * how a program's text is made one that passes. */
#include <string.h>

#include "k1_powiad.h"
#include "k1_test_host.h"

static struct k1_powiad p;

static int czyta(const char *b, size_t n)
{
    return k1_powiad_czytaj((const uint8_t *)b, n, &p) == 0;
}
#define CZYTA(t) czyta(t, sizeof t - 1)

static int popraw(const char *a, const char *b, const char *tytul, const char *tresc)
{
    return k1_powiad_popraw(a, b, &p) == 0 && strcmp(p.tytul, tytul) == 0 && strcmp(p.tresc, tresc) == 0;
}

static void czytanie(void)
{
    char b[K1_POWIAD_MAKS + 2];
    EXPECT(CZYTA("Nowa wiadomość od Oli\0Hej, będziesz jutro?") && strcmp(p.tytul, "Nowa wiadomość od Oli") == 0 &&
           strcmp(p.tresc, "Hej, będziesz jutro?") == 0);
    EXPECT(CZYTA("T\0") && p.tytul[0] == 'T' && p.tresc[0] == '\0');
    EXPECT(CZYTA("\xf0\x9f\x98\x80\0ok"));
    memset(&p, 'x', sizeof p);
    EXPECT(!CZYTA("") && !CZYTA("T") && !CZYTA("\0") && !CZYTA("\0T") && !CZYTA("Bez konca"));
    EXPECT(p.tytul[0] == 'x'); /* refused: as it was */
    EXPECT(!CZYTA("a\0b\0c") && !CZYTA("a\0b\0"));                  /* a second end */
    EXPECT(!CZYTA(" a\0b") && !CZYTA("a \0b") && !CZYTA("a\0 b") && !CZYTA("a\0b ")); /* spaces at the ends */
    EXPECT(!CZYTA("a\nb\0c") && !CZYTA("a\0b\tc") && !CZYTA("a\0\x1b[2J")); /* control characters */
    EXPECT(!CZYTA("a\0\xe2\x80\xae" "b") && !CZYTA("a\xe2\x80\x8b" "b\0c") && !CZYTA("\xef\xbb\xbf" "a\0b")); /* turned, invisible */
    EXPECT(!CZYTA("\xc3\0b") && !CZYTA("a\0\xc0\xaf") && !CZYTA("a\0\xed\xa0\x80"));           /* bad UTF-8 */
    memset(b, 'a', sizeof b);
    b[K1_POWIAD_TYTUL] = '\0';
    EXPECT(czyta(b, K1_POWIAD_MAKS) && strlen(p.tytul) == K1_POWIAD_TYTUL && strlen(p.tresc) == K1_POWIAD_TRESC);
    EXPECT(!czyta(b, K1_POWIAD_MAKS + 1));
    b[K1_POWIAD_TYTUL] = 'a', b[K1_POWIAD_TYTUL + 1] = '\0';
    EXPECT(!czyta(b, K1_POWIAD_TYTUL + 3)); /* a title one byte too long */
    b[1] = '\0';
    EXPECT(!czyta(b, 2 + K1_POWIAD_TRESC + 1)); /* a body */
}

static void zapis(void)
{
    uint8_t b[K1_POWIAD_MAKS];
    struct k1_powiad z = { "Tytuł", "Treść" }, zly = { "", "Treść" }, spacja = { "a ", "" };
    size_t n = k1_powiad_zapisz(&z, b, sizeof b);
    EXPECT(n == strlen("Tytuł") + 1 + strlen("Treść") && k1_powiad_czytaj(b, n, &p) == 0 && memcmp(&p, &z, sizeof p) == 0);
    EXPECT(k1_powiad_zapisz(&z, b, n - 1) == 0 && k1_powiad_zapisz(&zly, b, sizeof b) == 0 &&
           k1_powiad_zapisz(&spacja, b, sizeof b) == 0);
}

static void poprawianie(void)
{
    char d[1200];
    uint8_t b[K1_POWIAD_MAKS];
    EXPECT(popraw("Ola", "Hej!\nBędziesz   jutro?\r\n", "Ola", "Hej! Będziesz jutro?"));
    EXPECT(popraw("  \t ", " Sama treść ", "Sama treść", "") && popraw(NULL, "Treść", "Treść", ""));
    EXPECT(popraw("A\xe2\x80\xae" "B\x01" "C\xc3", "x\xe2\x80\x8b" "y", "ABC", "xy"));
    EXPECT(popraw("\xe2\x9d\xa4\xef\xb8\x8f tak", "", "\xe2\x9d\xa4 tak", "")); /* a heart without its variation selector */
    EXPECT(popraw("a\xc2\xa0\xe2\x80\x83" "b", NULL, "a b", ""));               /* spaces of other widths */
    EXPECT(k1_powiad_popraw(NULL, NULL, &p) != 0 && k1_powiad_popraw(" ", "\xe2\x80\x8b\n", &p) != 0);
    memset(d, 'a', sizeof d - 1);
    d[sizeof d - 1] = '\0';
    EXPECT(k1_powiad_popraw(d, d, &p) == 0 && strlen(p.tytul) == K1_POWIAD_TYTUL && strlen(p.tresc) == K1_POWIAD_TRESC &&
           strcmp(p.tresc + K1_POWIAD_TRESC - 4, "a\xe2\x80\xa6") == 0);
    for (size_t i = strlen(p.tytul); i < sizeof p.tytul; i++) /* nothing of the cut text stays behind its end */
        EXPECT(p.tytul[i] == '\0');
    d[K1_POWIAD_TYTUL] = '\0'; /* exactly as long as it may be: whole */
    EXPECT(k1_powiad_popraw(d, NULL, &p) == 0 && strcmp(p.tytul, d) == 0);
    for (int i = 0; i < 300; i++) /* letters of two bytes: never cut in the middle */
        memcpy(d + 2 * i, "ą", 2);
    for (size_t j = 0; j < 4; j++) { /* the cut at every place of the letter; a space before it */
        memset(d, 'b', j);
        d[600] = '\0';
        d[K1_POWIAD_TYTUL - 6] = ' ';
        EXPECT(k1_powiad_popraw(d + (j & 1), d, &p) == 0 && k1_powiad_zapisz(&p, b, sizeof b) > 0);
        for (size_t i = strlen(p.tresc); i < sizeof p.tresc; i++)
            EXPECT(p.tresc[i] == '\0');
    }
}

int main(void)
{
    czytanie();
    zapis();
    poprawianie();
    return K1_TEST_KONIEC("test_powiad");
}
