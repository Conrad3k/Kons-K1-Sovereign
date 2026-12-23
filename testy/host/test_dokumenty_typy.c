/* K1 — host test of the types of files (k1_dok_typ.c) and of files saved by an older K1 looked at once more
 * (src/skarbiec/dok_typy.c). Part of test_dokumenty (test_dokumenty.h). */
#define K1_TEST_CZESC
#include "k1_bajty.h"
#include "test_dokumenty.h"

void test_typy(void)
{
    static const uint8_t png[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0 };
    static const uint8_t jpg[] = { 0xff, 0xd8, 0xff, 0xe0 };
    EXPECT(k1_dok_typ(png, sizeof png, 100) == K1_TYP_PNG && k1_dok_typ(jpg, 4, 4) == K1_TYP_JPEG);
    EXPECT(k1_dok_typ((const uint8_t *)"%PDF-1.7", 8, 8) == K1_TYP_PDF);
    EXPECT(k1_dok_typ((const uint8_t *)"PK\x03\x04", 4, 4) == K1_TYP_ZIP);
    EXPECT(k1_dok_typ((const uint8_t *)"Zażółć\n\tgęślą", 17, 17) == K1_TYP_TEKST);
    EXPECT(k1_dok_typ((const uint8_t *)"", 0, 0) == K1_TYP_TEKST);
    EXPECT(k1_dok_typ((const uint8_t *)"ab\0cd", 5, 5) == K1_TYP_INNY);
    EXPECT(k1_dok_typ((const uint8_t *)"ab\xc5", 3, 10) == K1_TYP_TEKST); /* a letter cut by the sample */
    EXPECT(k1_dok_typ((const uint8_t *)"ab\xc5", 3, 3) == K1_TYP_INNY);   /* …or by the end of the file */
    EXPECT(k1_dok_typ((const uint8_t *)"\x1b[2J", 4, 4) == K1_TYP_INNY);  /* terminal codes are not text */
}

static uint8_t b[8192];

/* An entry of a ZIP at b + i: a local header, its name, `dl` bytes of data; where the next one goes. */
static size_t wpis_zip(size_t i, const char *nazwa, const char *dane, size_t dl)
{
    size_t n = strlen(nazwa);
    memset(b + i, 0, 30);
    memcpy(b + i, "PK\x03\x04", 4);
    b[i + 26] = (uint8_t)n;
    memcpy(b + i + 30, nazwa, n);
    memcpy(b + i + 30 + n, dane, dl);
    return i + 30 + n + dl;
}

static int typ_zip(const char *const *nazwy, int ile)
{
    size_t n = 0;
    for (int i = 0; i < ile; i++)
        n = wpis_zip(n, nazwy[i], "PK dane", 7);
    return k1_dok_typ(b, n, n + 100000);
}

static int odf(const char *rodzaj)
{
    size_t n = wpis_zip(0, "mimetype", rodzaj, strlen(rodzaj));
    n = wpis_zip(n, "content.xml", "<x/>", 4);
    return k1_dok_typ(b, n, n);
}

static void test_dokumenty_biurowe(void)
{
    static const char *const word[] = { "[Content_Types].xml", "_rels/.rels", "word/document.xml" };
    static const char *const excel[] = { "[Content_Types].xml", "docProps/app.xml", "xl/workbook.xml" };
    static const char *const point[] = { "_rels/.rels", "docProps/thumbnail.jpeg", "ppt/presentation.xml", "ppt/embeddings/a.xlsx" };
    static const char *const google[] = { "word/numbering.xml", "word/document.xml", "_rels/.rels" };
    static const char *const zwykly[] = { "raport.docx", "[Content_Types].xml", "word/document.xml" };
    static const char *const folder[] = { "word/", "word/lista.txt" };
    EXPECT(odf("application/vnd.oasis.opendocument.text") == K1_TYP_ODT);
    EXPECT(odf("application/vnd.oasis.opendocument.text-template") == K1_TYP_ODT);
    EXPECT(odf("application/vnd.oasis.opendocument.spreadsheet") == K1_TYP_ODS);
    EXPECT(odf("application/vnd.oasis.opendocument.presentation") == K1_TYP_ODP);
    EXPECT(odf("application/epub+zip") == K1_TYP_ZIP);
    EXPECT(typ_zip(word, 3) == K1_TYP_DOCX && typ_zip(word, 2) == K1_TYP_ZIP);
    EXPECT(typ_zip(excel, 3) == K1_TYP_XLSX && typ_zip(point, 4) == K1_TYP_PPTX && typ_zip(google, 3) == K1_TYP_DOCX);
    EXPECT(typ_zip(zwykly, 3) == K1_TYP_ZIP); /* an archive with a document inside, not compressed */
    EXPECT(typ_zip(folder, 2) == K1_TYP_ZIP); /* an archive of a folder called "word" */
    EXPECT(k1_dok_typ((const uint8_t *)"{\\rtf1\\ansi tekst}", 18, 18) == K1_TYP_RTF);
}

/* A file of Office 97–2003 whose directory (its first sector after the header) names `strumien`. */
static int ole(const char *strumien, size_t ile)
{
    memset(b, 0, 2048);
    memcpy(b, "\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1", 8);
    b[30] = 9;  /* sectors of 512 bytes */
    b[48] = 1;  /* the directory: the second sector */
    memcpy(b + 1024, "R\0o\0o\0t\0", 8);
    for (size_t i = 0; strumien[i]; i++)
        b[1024 + 128 + 2 * i] = (uint8_t)strumien[i];
    return k1_dok_typ(b, ile, 1u << 24);
}

static void test_stary_office(void)
{
    EXPECT(ole("WordDocument", 2048) == K1_TYP_DOC && ole("Workbook", 2048) == K1_TYP_XLS && ole("Book", 2048) == K1_TYP_XLS);
    EXPECT(ole("PowerPoint Document", 2048) == K1_TYP_PPT && ole("WordDocumentX", 2048) == K1_TYP_INNY);
    EXPECT(ole("WordDocument", 1100) == K1_TYP_INNY); /* the directory past what was read */
    b[512] = 0xec, b[513] = 0xa5;                     /* …then the first sector tells */
    EXPECT(k1_dok_typ(b, 1100, 1u << 24) == K1_TYP_DOC);
    memcpy(b + 512, "\x09\x08\x10\x00\x00\x06\x05\x00", 8);
    EXPECT(k1_dok_typ(b, 1100, 1u << 24) == K1_TYP_XLS);
    k1_z32(b + 48, 0xfffffffeu); /* a directory that is nowhere */
    b[512] = 1;
    EXPECT(k1_dok_typ(b, 1100, 1u << 24) == K1_TYP_INNY);
}

static int surowy(const char *p, size_t n)
{
    return k1_dok_typ((const uint8_t *)p, n, n + 1000);
}

static void test_filmy_archiwa(void)
{
    EXPECT(surowy("\0\0\0\x20" "ftypisom\0\0\2\0", 16) == K1_TYP_MP4 && surowy("\0\0\0\x14" "ftypqt  \0\0\2\0", 16) == K1_TYP_MP4);
    EXPECT(surowy("\0\0\0\x20" "ftypM4A \0\0\2\0", 16) == K1_TYP_INNY); /* music, not a film */
    EXPECT(surowy("\0\0\0\x20" "ftypheic\0\0\2\0", 16) == K1_TYP_INNY); /* a picture */
    EXPECT(surowy("\x1a\x45\xdf\xa3\x9f\x42\x86\x81\x01\x42\x82\x84webm", 16) == K1_TYP_WEBM);
    EXPECT(surowy("\x1a\x45\xdf\xa3\xa3\x42\x86\x81\x01\x42\x82\x88matroska", 20) == K1_TYP_MKV);
    EXPECT(surowy("\x1a\x45\xdf\xa3\xa3\x42\x86\x81\x01", 9) == K1_TYP_INNY);
    EXPECT(surowy("RIFF\0\0\0\0AVI LIST", 16) == K1_TYP_AVI);
    EXPECT(surowy("7z\xbc\xaf\x27\x1c\0\4", 8) == K1_TYP_ARCHIWUM && surowy("Rar!\x1a\x07\x01\0", 8) == K1_TYP_ARCHIWUM);
    EXPECT(surowy("\x1f\x8b\x08\0", 4) == K1_TYP_ARCHIWUM && surowy("\xfd" "7zXZ\0\0", 7) == K1_TYP_ARCHIWUM);
    EXPECT(surowy("BZh91AY&SY\1", 11) == K1_TYP_ARCHIWUM && surowy("BZh pomiar", 10) == K1_TYP_TEKST);
    memset(b, 0, 512);
    memcpy(b, "lista.txt", 9);
    memcpy(b + 257, "ustar", 5);
    EXPECT(k1_dok_typ(b, 512, 10240) == K1_TYP_ARCHIWUM && k1_dok_typ(b, 200, 10240) == K1_TYP_INNY);
    for (int t = 1; t <= K1_TYPY_MAKS; t++) /* every type has a name and, when of a family, the family's */
        EXPECT(k1_typ_nazwa(t)[0] != '\0' && (k1_typ_rodzina(t) == 0 || k1_rodzina_nazwa(k1_typ_rodzina(t)) != NULL));
}

/* The entry of `id` as an older K1 wrote it: with type `typ`. */
static void stary_typ(uint32_t id, uint8_t typ)
{
    uint8_t w[K1_DOK_WPIS_BAJTY];
    char n[32];
    uint32_t dl;
    snprintf(n, sizeof n, "m%u", id);
    EXPECT(ob_czytaj(K1_WL_DOKUMENTY, n, w, sizeof w, &dl) == 0 && dl == sizeof w);
    w[9] = typ;
    EXPECT(ob_zapisz(K1_WL_DOKUMENTY, n, w, sizeof w) == 0);
}

void test_typy_ponownie(void)
{
    static const char *const word[] = { "[Content_Types].xml", "_rels/.rels", "word/document.xml" };
    size_t n = 0;
    uint32_t dok, tekst, film, zdjecie;
    int krokow = 0, zmiana = 0;
    test_dokumenty_biurowe();
    test_stary_office();
    test_filmy_archiwa();
    for (int i = 0; i < 3; i++)
        n = wpis_zip(n, word[i], "PK dane", 7);
    dok = nowy(K1_FOLDER_DOKUMENTY, K1_DOK_PLIK, "umowa.docx", b, n, T0);
    tekst = nowy(K1_FOLDER_DOKUMENTY, K1_DOK_PLIK, "umowa.txt", (const uint8_t *)"tekst", 5, T0);
    film = nowy(K1_FOLDER_WIDEO, K1_DOK_PLIK, "film.webm", (const uint8_t *)"\x1a\x45\xdf\xa3\x42\x82\x84webm", 11, T0);
    zdjecie = nowy(K1_FOLDER_OBRAZY, K1_DOK_PLIK, "a.gif", (const uint8_t *)"GIF89a", 6, T0);
    EXPECT(dok_wpis(dok)->typ == K1_TYP_DOCX && dok_wpis(film)->typ == K1_TYP_WEBM); /* a new file: at once */
    stary_typ(dok, K1_TYP_ZIP);
    stary_typ(film, K1_TYP_INNY);
    ob_usun(K1_WL_DOKUMENTY, "rozpoznane");
    dok_wczytaj(T0 + 1);
    EXPECT(dok_wpis(dok)->typ == K1_TYP_ZIP && dok_typy_czeka());
    while (dok_typy_czeka() && krokow++ < 1000)
        zmiana = dok_typy_krok();
    EXPECT(!dok_typy_czeka() && zmiana == 1 && dok_typy_krok() == 0);
    EXPECT(dok_wpis(dok)->typ == K1_TYP_DOCX && dok_wpis(film)->typ == K1_TYP_WEBM && dok_wpis(tekst)->typ == K1_TYP_TEKST &&
           dok_wpis(zdjecie)->typ == K1_TYP_GIF && dok_wpis(dok)->zmieniono == T0 && dok_wpis(dok)->generacja == 1);
    dok_wczytaj(T0 + 2); /* written: the next start of the same K1 finds it done */
    EXPECT(dok_wpis(dok)->typ == K1_TYP_DOCX && !dok_typy_czeka());
}
