/* K1 — host test of the types of files (k1_dok_typ.c) and of files saved by an older K1 looked at once more
 * (src/skarbiec/dok_typy.c). Part of test_dokumenty (test_dokumenty.h). */
#define K1_TEST_CZESC
#include "k1_bajty.h"
#include "k1_tekst_kod.h"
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
    EXPECT(k1_dok_typ((const uint8_t *)"żółw\n\xc5", 9, 9) == K1_TYP_INNY); /* …or by the end of the file */
    EXPECT(k1_dok_typ((const uint8_t *)"\x1b[2J", 4, 4) == K1_TYP_INNY);  /* terminal codes are not text */
}

/* The text p[0..n) is in `kod` and says `utf8`; cut anywhere it is never read past its end (ASan) nor longer than given. */
static void kod(const char *p, size_t n, enum k1_kod kod, const char *utf8)
{
    char c[256];
    size_t d;
    EXPECT(k1_kod_tekstu((const uint8_t *)p, n, n) == kod && k1_dok_typ((const uint8_t *)p, n, n) == K1_TYP_TEKST);
    d = k1_na_utf8(kod, (const uint8_t *)p, n, c, sizeof c);
    EXPECT(d == strlen(utf8) && memcmp(c, utf8, d) == 0);
    EXPECT(k1_na_utf8(kod, (const uint8_t *)p, n, c, d - 1) == SIZE_MAX && k1_na_utf8(kod, (const uint8_t *)p, n, c, d) == d);
    for (size_t i = 1; i < n; i++) {
        uint8_t *u = malloc(i);
        if (u == NULL)
            break;
        memcpy(u, p, i);
        k1_kod_tekstu(u, i, i);
        EXPECT(k1_na_utf8(kod, u, i, c, sizeof c) <= d);
        free(u);
    }
}

/* 0.30.0: texts in the encodings of old programs. */
void test_kodowania(void)
{
    static const char pangram[] = "Zażółć gęślą jaźń. ZAŻÓŁĆ GĘŚLĄ JAŹŃ\r\n";
    kod(pangram, sizeof pangram - 1, K1_KOD_UTF8, pangram);
    kod("\xef\xbb\xbf" "ąb", 6, K1_KOD_UTF8, "ąb"); /* the mark of Notepad goes */
    kod("Za\xbf\xf3\xb3\xe6 g\xea\x9cl\xb9 ja\x9f\xf1. ZA\xaf\xd3\xa3\xc6 G\xca\x8cL\xa5 JA\x8f\xd1\r\n", 38, K1_KOD_WIN1250, pangram);
    kod("Za\xbf\xf3\xb3\xe6 g\xea\xb6l\xb1 ja\xbc\xf1. ZA\xaf\xd3\xa3\xc6 G\xca\xa6L\xa1 JA\xac\xd1\r\n", 38, K1_KOD_ISO2, pangram);
    kod("m\xb9ka", 4, K1_KOD_WIN1250, "mąka");
    kod("m\xb1ka", 4, K1_KOD_ISO2, "mąka");
    kod("cena: 5 \x80 \x84x\x94", 13, K1_KOD_WIN1250, "cena: 5 € „x”");
    kod("cze\xe6", 4, K1_KOD_WIN1250, "czeć"); /* the same letter in both */
    kod("\xff\xfe" "a\0\x05\x01\x3d\xd8\x00\xde", 10, K1_KOD_UTF16LE, "aą😀");
    kod("\xfe\xff\0a\x01\x05\xd8\x3d\xde\x00", 10, K1_KOD_UTF16BE, "aą😀");
    /* not a text K1 reads: a control character, a character Windows-1250 does not have, Cyrillic, halves of a pair */
    EXPECT(k1_kod_tekstu((const uint8_t *)"m\xb9ka\1", 5, 5) == K1_KOD_INNY && k1_kod_tekstu((const uint8_t *)"cia\x88o tekst", 11, 11) == K1_KOD_INNY);
    EXPECT(k1_kod_tekstu((const uint8_t *)"\xcf\xf0\xe8\xe2\xe5\xf2, \xec\xe8\xf0", 11, 11) == K1_KOD_INNY);
    EXPECT(k1_kod_tekstu((const uint8_t *)"\xff\xfe\x3d\xd8" "a\0", 6, 6) == K1_KOD_INNY &&
           k1_kod_tekstu((const uint8_t *)"\xff\xfe\x01\x00", 4, 4) == K1_KOD_INNY && k1_kod_tekstu((const uint8_t *)"\xff\xfe" "a", 3, 3) == K1_KOD_INNY);
    EXPECT(k1_kod_tekstu((const uint8_t *)"\xff\xfe" "a", 3, 9) == K1_KOD_UTF16LE); /* cut by the sample */
    EXPECT(strcmp(k1_kod_nazwa(K1_KOD_WIN1250), "Windows-1250") == 0 && strcmp(k1_kod_nazwa(K1_KOD_ISO2), "ISO 8859-2") == 0);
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
    static const char *const visio[] = { "[Content_Types].xml", "_rels/.rels", "visio/document.xml" };
    static const char *const pages[] = { "Index/Document.iwa", "Index/Metadata.iwa", "Metadata/Properties.plist" };
    static const char *const keynote[] = { "Index/Document.iwa", "Index/Slide-8112.iwa" };
    static const char *const dawny[] = { "QuickLook/Thumbnail.jpg", "index.xml" };
    static const char *const strona[] = { "index.xml", "styl.css" };
    static const char *const zwykly[] = { "raport.docx", "[Content_Types].xml", "word/document.xml" };
    static const char *const folder[] = { "word/", "word/lista.txt" };
    EXPECT(odf("application/vnd.oasis.opendocument.text") == K1_TYP_ODT);
    EXPECT(odf("application/vnd.oasis.opendocument.text-template") == K1_TYP_ODT);
    EXPECT(odf("application/vnd.oasis.opendocument.spreadsheet") == K1_TYP_ODS);
    EXPECT(odf("application/vnd.oasis.opendocument.presentation") == K1_TYP_ODP);
    EXPECT(odf("application/vnd.oasis.opendocument.graphics") == K1_TYP_ODG);
    EXPECT(odf("application/vnd.oasis.opendocument.formula") == K1_TYP_DOKUMENT && odf("application/epub+zip") == K1_TYP_EPUB);
    EXPECT(odf("application/vnd.sun.xml.writer") == K1_TYP_DOKUMENT && odf("application/vnd.sun.xml.calc") == K1_TYP_ARKUSZ);
    EXPECT(odf("application/x-vnd.corel.zcf.draw.document+zip") == K1_TYP_RYSUNEK && odf("image/openraster") == K1_TYP_ZIP);
    EXPECT(typ_zip(word, 3) == K1_TYP_DOCX && typ_zip(word, 2) == K1_TYP_ZIP);
    EXPECT(typ_zip(excel, 3) == K1_TYP_XLSX && typ_zip(point, 4) == K1_TYP_PPTX && typ_zip(google, 3) == K1_TYP_DOCX);
    EXPECT(typ_zip(visio, 3) == K1_TYP_RYSUNEK && typ_zip(pages, 3) == K1_TYP_DOKUMENT && typ_zip(dawny, 2) == K1_TYP_DOKUMENT);
    EXPECT(typ_zip(keynote, 2) == K1_TYP_PREZENTACJA && typ_zip(strona, 2) == K1_TYP_ZIP);
    EXPECT(typ_zip(zwykly, 3) == K1_TYP_ZIP); /* an archive with a document inside, not compressed */
    EXPECT(typ_zip(folder, 2) == K1_TYP_ZIP); /* an archive of a folder called "word" */
    EXPECT(k1_dok_typ((const uint8_t *)"{\\rtf1\\ansi tekst}", 18, 18) == K1_TYP_RTF);
}

/* One entry of an OLE2 directory at `m`: its name, the entries to its left and right, its first child (0xffffffff: none). */
static void wpis_ole(size_t m, const char *nazwa, uint32_t lewy, uint32_t prawy, uint32_t dziecko)
{
    memset(b + m, 0, 128);
    for (size_t i = 0; nazwa[i]; i++)
        b[m + 2 * i] = (uint8_t)nazwa[i];
    k1_z32(b + m + 68, lewy);
    k1_z32(b + m + 72, prawy);
    k1_z32(b + m + 76, dziecko);
}

#define NIC 0xffffffffu

/* A file of Office 97–2003: the table of sectors in the first one, the directory in sectors 1 and 3 (in that order).
 * `strumien` is a child of the root in its second part; an object in the document has `obcy`, deeper. */
static void ole_plik(const char *strumien, const char *obcy)
{
    memset(b, 0, 4096);
    memcpy(b, "\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1", 8);
    b[30] = 9; /* sectors of 512 bytes */
    k1_z32(b + 48, 1);
    memset(b + 76, 0xff, 436);
    k1_z32(b + 76, 0);
    memset(b + 512, 0xff, 512);
    k1_z32(b + 512 + 4, 3);
    k1_z32(b + 512 + 12, 0xfffffffeu);
    wpis_ole(1024, "Root Entry", NIC, NIC, 2);
    wpis_ole(1024 + 128, obcy, NIC, NIC, NIC);
    wpis_ole(1024 + 256, "ObjectPool", 3, 5, 1);
    wpis_ole(1024 + 384, "1Table", NIC, NIC, NIC);
    wpis_ole(2048, "", NIC, NIC, NIC);
    wpis_ole(2048 + 128, strumien, NIC, NIC, NIC);
}

static int ole(const char *strumien, size_t ile)
{
    ole_plik(strumien, "Data");
    return k1_dok_typ(b, ile, 1u << 24);
}

static void test_stary_office(void)
{
    EXPECT(ole("WordDocument", 4096) == K1_TYP_DOC && ole("Workbook", 4096) == K1_TYP_XLS && ole("Book", 4096) == K1_TYP_XLS);
    EXPECT(ole("PowerPoint Document", 4096) == K1_TYP_PPT && ole("WordDocumentX", 4096) == K1_TYP_INNY);
    EXPECT(ole("VisioDocument", 4096) == K1_TYP_RYSUNEK && ole("Quill", 4096) == K1_TYP_RYSUNEK); /* Visio, Publisher */
    EXPECT(ole("MatOST", 4096) == K1_TYP_DOKUMENT && ole("StarDrawDocument3", 4096) == K1_TYP_RYSUNEK);
    ole_plik("WordDocument", "Workbook"); /* a text with a sheet inside is a text */
    EXPECT(k1_dok_typ(b, 4096, 4096) == K1_TYP_DOC);
    ole_plik("Nieznany", "Workbook"); /* …and an unknown file with one is unknown */
    EXPECT(k1_dok_typ(b, 4096, 4096) == K1_TYP_INNY);
    k1_z32(b + 2048 + 128 + 68, 2); /* a tree that goes round */
    k1_z32(b + 512 + 12, 1);        /* …and a chain that does */
    EXPECT(k1_dok_typ(b, 4096, 4096) == K1_TYP_INNY);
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
    EXPECT(surowy("\0\0\0\x20" "ftypM4A \0\0\2\0", 16) == K1_TYP_M4A); /* music, not a film */
    EXPECT(surowy("\0\0\0\x20" "ftypheic\0\0\2\0", 16) == K1_TYP_HEIC); /* a picture */
    EXPECT(surowy("\0\0\0\x1c" "ftypmif1\0\0\0\0mif1avif", 24) == K1_TYP_AVIF && surowy("\0\0\0\x18" "ftypmif1\0\0\0\0mif1", 20) == K1_TYP_INNY);
    EXPECT(surowy("OggS\0\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\1\x13OpusHead", 36) == K1_TYP_OPUS);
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

static int caly(const char *t)
{
    return k1_dok_typ((const uint8_t *)t, strlen(t), strlen(t));
}

/* The formats of office programs besides those of Office and OpenDocument (k1_dok_biuro.c). */
static void test_inne_binarne(void)
{
    EXPECT(surowy("II*\0\x08\0\0\0", 8) == K1_TYP_TIFF && surowy("MM\0*\0\0\0\x08", 8) == K1_TYP_TIFF);
    EXPECT(surowy("8BPS\0\1\0\0", 8) == K1_TYP_RYSUNEK && surowy("\xd7\xcd\xc6\x9a\0\0", 6) == K1_TYP_RYSUNEK);
    EXPECT(surowy("RIFF\0\0\0\0CDR9vrsn", 16) == K1_TYP_RYSUNEK);
    EXPECT(surowy("\xffWPC\x10\0\0\0\1\x0a\0\0\0\0\0\0", 16) == K1_TYP_DOKUMENT);
    EXPECT(surowy("\xffWPC\x10\0\0\0\1\x16\0\0\0\0\0\0", 16) == K1_TYP_RYSUNEK);
    EXPECT(surowy("\0\0\2\0\6\4\6\0", 8) == K1_TYP_ARKUSZ && surowy("\x09\4\6\0\0\0", 6) == K1_TYP_XLS);
    memset(b, 0, 256);
    b[0] = 1;
    memcpy(b + 40, " EMF", 4);
    EXPECT(k1_dok_typ(b, 256, 256) == K1_TYP_RYSUNEK && k1_dok_typ(b, 43, 256) == K1_TYP_INNY);
    memset(b, 0, 256); /* dBase: two fields */
    memcpy(b, "\x03\x63\x0c\x17", 4);
    b[8] = 97, b[10] = 20, b[96] = 0x0d;
    EXPECT(k1_dok_typ(b, 256, 256) == K1_TYP_ARKUSZ);
    b[2] = 13; /* no such month */
    EXPECT(k1_dok_typ(b, 256, 256) == K1_TYP_INNY);
    b[2] = 12, b[96] = 0;
    EXPECT(k1_dok_typ(b, 256, 256) == K1_TYP_INNY);
}

/* The formats written as text (k1_dok_tekst.c). */
static void test_tekstowe(void)
{
    EXPECT(caly("<!DOCTYPE html>\n<title>a</title>") == K1_TYP_HTML && caly("\n <!-- z sieci -->\n<HTML lang=pl>") == K1_TYP_HTML);
    EXPECT(caly("<?xml version=\"1.0\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\"/>") == K1_TYP_SVG);
    EXPECT(caly("<!DOCTYPE svg PUBLIC \"a\" \"b\" [\n <!ENTITY c \"d\">\n]>\n<svg></svg>") == K1_TYP_SVG);
    EXPECT(caly("<svgx/>") == K1_TYP_TEKST && caly("<notatka>html</notatka>") == K1_TYP_TEKST && caly("a <html>") == K1_TYP_TEKST);
    EXPECT(caly("<office:document a=\"1\" office:mimetype=\"application/vnd.oasis.opendocument.spreadsheet\">") == K1_TYP_ODS);
    EXPECT(caly("<FictionBook xmlns=\"a\">") == K1_TYP_DOKUMENT && caly("<Workbook xmlns=\"urn:inne\">") == K1_TYP_TEKST);
    EXPECT(caly("<Workbook xmlns=\"urn:schemas-microsoft-com:office:spreadsheet\">") == K1_TYP_ARKUSZ);
    EXPECT(caly("TABLE\r\n0,1\r\n\"EXCEL\"\r\n") == K1_TYP_ARKUSZ && caly("  0\nSECTION\n  2\nHEADER\n") == K1_TYP_RYSUNEK);
    EXPECT(caly("ID;PWXL;N;E\nP;PGeneral\n") == K1_TYP_ARKUSZ && caly("ID;Produkt;Cena\n1;mleko;4\n") == K1_TYP_CSV);
    EXPECT(caly("%!PS-Adobe-3.0 EPSF-3.0\n%%Title: a\n") == K1_TYP_RYSUNEK && caly("%!PS-Adobe-3.0\n%%Title: a\n") == K1_TYP_TEKST);
}

static void test_csv(void)
{
    static const char dlugi[] = "a;b;c\n1;2;3\n4;5;6\n7;8";
    EXPECT(caly("data;kwota;opis\r\n2026-12-01;12,50;\"chleb; masło\"\r\n") == K1_TYP_CSV);
    EXPECT(caly("imię,wiek\nOla,21\nJan,30\n") == K1_TYP_CSV && caly("imię,wiek\nOla,21\n") == K1_TYP_TEKST);
    EXPECT(caly("a\tb\tc\n1\t2\t3\n") == K1_TYP_CSV && caly("\ta\tb\tc\n\t1\t2\t3\n") == K1_TYP_TEKST);
    EXPECT(caly("Kup chleb, masło, ser.\nZadzwoń, napisz, zapytaj.\nA, b, c.\n") == K1_TYP_TEKST);
    EXPECT(caly("int a;\nint b;\nint c;\n") == K1_TYP_TEKST && caly("int a;\r\nint b;\r\nint c;\r\n") == K1_TYP_TEKST);
    EXPECT(caly("a;\"b\nc\";d\n1;2;3\n") == K1_TYP_CSV && caly("a;b;c\n1;2\n3;4;5\n") == K1_TYP_TEKST);
    EXPECT(caly("data;opis;kwota\n1;\"\xb3\xb9ka\";2\n") == K1_TYP_CSV); /* Windows-1250: a bank's table */
    EXPECT(caly(dlugi) == K1_TYP_TEKST); /* its last line is whole and shorter… */
    EXPECT(k1_dok_typ((const uint8_t *)dlugi, sizeof dlugi - 1, 1000) == K1_TYP_CSV); /* …or only cut by the sample */
    for (int t = 1; t <= K1_TYPY_MAKS; t++)
        EXPECT(!k1_typ_tekstowy(t) || k1_dok_otwiera(K1_APL_NOTATKI, t));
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
    test_inne_binarne();
    test_tekstowe();
    test_csv();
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
