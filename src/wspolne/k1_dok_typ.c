/* K1 — the type of a file from the first bytes of its content, never from its name (split from k1_dokument.c in
 * 0.28.5, with the documents, films and archives; ADR 0104). skarbiec asks with the first piece of the file (up to
 * 1 MiB), czytnik with its first few KB: a type that only later bytes would tell is then the more general one ("Archiwum
 * ZIP", "Plik"). Untrusted bytes: nothing is read past `n` (fuzz_dokument.c). See k1_dokument.h. */
#include <string.h>

#include "k1_bajty.h"
#include "k1_dokument.h"

#define ZIP_NAGLOWEK 30 /* a local header of a ZIP up to the name of its entry */

/* Text: UTF-8 without control characters other than tab, line breaks and form feed. A character cut by the
 * end of the sample (when there is more content) does not count against it. */
static int tekst(const uint8_t *p, size_t n, uint64_t calosc)
{
    size_t i = 0;
    while (i < n) {
        uint32_t k;
        size_t d = k1_dok_utf8(p + i, n - i, &k);
        if (d == 0)
            return calosc > n && n - i < 4 && (p[i] & 0xc0) == 0xc0;
        if ((k < 0x20 && k != '\t' && k != '\n' && k != '\r' && k != '\f') || k == 0x7f)
            return 0;
        i += d;
    }
    return 1;
}

/* BMP: "BM" is too short to tell by, so also the size of the header that follows (one of the versions Windows and
 * OS/2 wrote: 12, 40, 52, 56, 64, 108, 124 bytes). */
static int bmp(const uint8_t *p, size_t n)
{
    static const uint8_t naglowki[] = { 12, 40, 52, 56, 64, 108, 124 };
    if (n < 18 || p[0] != 'B' || p[1] != 'M' || p[15] != 0 || p[16] != 0 || p[17] != 0)
        return 0;
    return memchr(naglowki, p[14], sizeof naglowki) != NULL;
}

/* MP3 (0.17.5): a tag ID3v2 first ("ID3", version 2..4), or the header of an MPEG audio frame of layer III — the sync of
 * 11 bits, a version that exists, a bit rate that is not "free" or wrong, a sample rate that exists. */
static int mp3(const uint8_t *p, size_t n)
{
    if (n >= 10 && memcmp(p, "ID3", 3) == 0 && p[3] >= 2 && p[3] <= 4 &&
        (p[6] | p[7] | p[8] | p[9]) < 0x80)
        return 1;
    return n >= 4 && p[0] == 0xff && (p[1] & 0xe0) == 0xe0 && (p[1] >> 3 & 3) != 1 && (p[1] >> 1 & 3) == 1 &&
           (p[2] >> 4) != 0 && (p[2] >> 4) != 15 && (p[2] >> 2 & 3) != 3;
}

/* Ogg Vorbis: the first page of a stream ("OggS", version 0, "the first page" flag) whose first packet is the
 * identification header of Vorbis. Other Ogg (Opus, FLAC in Ogg) is a file without a type of music yet. */
static int vorbis(const uint8_t *p, size_t n)
{
    size_t poczatek;
    if (n < 28 || memcmp(p, "OggS", 4) != 0 || p[4] != 0 || (p[5] & 2) == 0 || p[26] == 0)
        return 0;
    poczatek = 27 + (size_t)p[26];
    return n >= poczatek + 7 && memcmp(p + poczatek, "\x01vorbis", 7) == 0;
}

/* 1 when the `n` bytes at `p` start with the text `t`. */
static int zaczyna(const uint8_t *p, size_t n, const char *t)
{
    size_t d = strlen(t);
    return n >= d && memcmp(p, t, d) == 0;
}

/* OpenDocument: a ZIP whose first entry is "mimetype", not compressed — the kind of the document in plain text. */
static int opendocument(const uint8_t *p, size_t n)
{
    static const char rodzaj[] = "application/vnd.oasis.opendocument.";
    size_t dl;
    if (n < ZIP_NAGLOWEK || k1_c16(p + 26) != 8 || !zaczyna(p + ZIP_NAGLOWEK, n - ZIP_NAGLOWEK, "mimetype"))
        return 0;
    dl = ZIP_NAGLOWEK + 8 + (size_t)k1_c16(p + 28);
    if (n < dl || !zaczyna(p + dl, n - dl, rodzaj))
        return 0;
    p += dl + sizeof rodzaj - 1;
    n -= dl + sizeof rodzaj - 1;
    if (zaczyna(p, n, "text"))
        return K1_TYP_ODT;
    if (zaczyna(p, n, "spreadsheet"))
        return K1_TYP_ODS;
    return zaczyna(p, n, "presentation") ? K1_TYP_ODP : 0;
}

/* The next local header of a ZIP in p[i..n), or n. Found by its mark: an entry written as a stream does not say its size
 * before its data. */
static size_t zip_nastepny(const uint8_t *p, size_t n, size_t i)
{
    while (i + ZIP_NAGLOWEK <= n) {
        const uint8_t *z = memchr(p + i, 'P', n - ZIP_NAGLOWEK - i + 1);
        if (z == NULL)
            return n;
        i = (size_t)(z - p);
        if (memcmp(z, "PK\x03\x04", 4) == 0)
            return i;
        i++;
    }
    return n;
}

/* Office Open XML (Word, Excel, PowerPoint since 2007): a ZIP with the parts of a package and a folder of the program.
 * Its first entry already belongs to the package — an ordinary ZIP with a .docx inside is an archive. */
static int openxml(const uint8_t *p, size_t n)
{
    static const struct {
        const char *folder;
        int typ;
    } programy[] = { { "word/", K1_TYP_DOCX }, { "xl/", K1_TYP_XLSX }, { "ppt/", K1_TYP_PPTX } };
    static const char *const czesci[] = { "[Content_Types].xml", "_rels/.rels" };
    int typ = 0, pakiet = 0;
    for (size_t i = 0; i < n; i = zip_nastepny(p, n, i + 1)) {
        const uint8_t *nazwa;
        size_t zostalo;
        int znana = 0;
        if (n - i < ZIP_NAGLOWEK)
            break;
        nazwa = p + i + ZIP_NAGLOWEK;
        zostalo = n - i - ZIP_NAGLOWEK;
        for (size_t k = 0; k < sizeof programy / sizeof programy[0]; k++)
            if (zaczyna(nazwa, zostalo, programy[k].folder)) {
                typ = typ != 0 ? typ : programy[k].typ;
                znana = 1;
            }
        for (size_t k = 0; k < sizeof czesci / sizeof czesci[0]; k++)
            if (zaczyna(nazwa, zostalo, czesci[k]))
                pakiet = znana = 1;
        if (i == 0 && !znana && !zaczyna(nazwa, zostalo, "docProps/") && !zaczyna(nazwa, zostalo, "customXml/"))
            return 0;
        if (typ != 0 && pakiet)
            return typ;
    }
    return 0;
}

static int zip(const uint8_t *p, size_t n)
{
    int typ = opendocument(p, n);
    if (typ == 0)
        typ = openxml(p, n);
    return typ != 0 ? typ : K1_TYP_ZIP;
}

/* The documents of Office 97–2003: a file system of its own inside the file (OLE2). Its directory names the streams in
 * UTF-16; when the directory lies past `n`, the first sector of data tells (its marks are those `file` knows). */
static int stary_office(const uint8_t *p, size_t n)
{
    static const struct {
        const char *strumien;
        int typ;
    } strumienie[] = { { "WordDocument", K1_TYP_DOC }, { "Workbook", K1_TYP_XLS }, { "Book", K1_TYP_XLS },
                       { "PowerPoint Document", K1_TYP_PPT } };
    size_t sektor, katalog;
    if (n < 52 || (k1_c16(p + 30) != 9 && k1_c16(p + 30) != 12))
        return 0;
    sektor = (size_t)1 << k1_c16(p + 30);
    katalog = ((size_t)k1_c32(p + 48) + 1) * sektor;
    for (size_t w = katalog; w + 128 <= n && w < katalog + sektor; w += 128) /* the entries of its first sector */
        for (size_t s = 0; s < sizeof strumienie / sizeof strumienie[0]; s++) {
            size_t d = strlen(strumienie[s].strumien) + 1, i; /* with the NUL */
            for (i = 0; i < d && p[w + 2 * i] == (uint8_t)strumienie[s].strumien[i] && p[w + 2 * i + 1] == 0; i++)
                ;
            if (i == d)
                return strumienie[s].typ;
        }
    if (n < sektor + 8)
        return 0;
    p += sektor;
    if (p[0] == 0xec && p[1] == 0xa5)
        return K1_TYP_DOC;
    if (p[0] == 0x09 && p[1] == 0x08 && p[2] <= 0x10 && p[3] == 0 && p[4] == 0 && (p[5] == 5 || p[5] == 6))
        return K1_TYP_XLS;
    return (p[0] == 0 || p[0] == 0x0f) && p[1] == 0 && p[2] == 0xe8 && p[3] == 0x03 ? K1_TYP_PPT : 0;
}

/* MP4 and MOV: the box "ftyp" with a kind of file that holds a film (the same box starts pictures and music: HEIC, M4A). */
static int mp4(const uint8_t *p, size_t n)
{
    static const char *const filmy[] = { "iso", "mp4", "avc1", "M4V", "qt  ", "dash", "MSNV", "3g", "f4v" };
    if (n < 12 || memcmp(p + 4, "ftyp", 4) != 0)
        return 0;
    for (size_t i = 0; i < sizeof filmy / sizeof filmy[0]; i++)
        if (zaczyna(p + 8, 4, filmy[i]))
            return 1;
    return 0;
}

/* Matroska and WebM: an EBML header that names one of them (in its first bytes); 0 for neither. */
static int matroska(const uint8_t *p, size_t n)
{
    size_t ile = n < 64 ? n : 64;
    if (n < 4 || memcmp(p, "\x1a\x45\xdf\xa3", 4) != 0)
        return 0;
    for (size_t i = 4; i < ile; i++) {
        if (zaczyna(p + i, ile - i, "webm"))
            return K1_TYP_WEBM;
        if (zaczyna(p + i, ile - i, "matroska"))
            return K1_TYP_MKV;
    }
    return 0;
}

/* Archives K1 does not open: 7z, RAR, gzip, xz, bzip2, Zstandard, tar. */
static int archiwum(const uint8_t *p, size_t n)
{
    static const struct {
        uint8_t dl, b[6];
    } znaki[] = { { 6, { '7', 'z', 0xbc, 0xaf, 0x27, 0x1c } }, { 6, { 'R', 'a', 'r', '!', 0x1a, 7 } },
                  { 3, { 0x1f, 0x8b, 8 } }, { 6, { 0xfd, '7', 'z', 'X', 'Z', 0 } }, { 4, { 0x28, 0xb5, 0x2f, 0xfd } } };
    for (size_t i = 0; i < sizeof znaki / sizeof znaki[0]; i++)
        if (n >= znaki[i].dl && memcmp(p, znaki[i].b, znaki[i].dl) == 0)
            return 1;
    if (n >= 10 && memcmp(p, "BZh", 3) == 0 && p[3] >= '1' && p[3] <= '9' && memcmp(p + 4, "1AY&SY", 6) == 0)
        return 1;
    return n >= 262 && memcmp(p + 257, "ustar", 5) == 0;
}

/* What a RIFF file holds. */
static int riff(const uint8_t *p, size_t n)
{
    if (n < 12 || memcmp(p, "RIFF", 4) != 0)
        return 0;
    if (memcmp(p + 8, "WEBP", 4) == 0)
        return K1_TYP_WEBP;
    if (memcmp(p + 8, "WAVE", 4) == 0)
        return K1_TYP_WAV;
    return memcmp(p + 8, "AVI ", 4) == 0 ? K1_TYP_AVI : 0;
}

/* The types with a mark at the start, 0 for none of them. */
static int po_znaku(const uint8_t *p, size_t n)
{
    static const uint8_t png[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    static const uint8_t ole[8] = { 0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1 };
    if (n >= 8 && memcmp(p, png, 8) == 0)
        return K1_TYP_PNG;
    if (n >= 3 && p[0] == 0xff && p[1] == 0xd8 && p[2] == 0xff)
        return K1_TYP_JPEG;
    if (zaczyna(p, n, "GIF87a") || zaczyna(p, n, "GIF89a"))
        return K1_TYP_GIF;
    if (bmp(p, n))
        return K1_TYP_BMP;
    if (zaczyna(p, n, "%PDF-"))
        return K1_TYP_PDF;
    if (zaczyna(p, n, "PK\x03\x04"))
        return zip(p, n);
    if (n >= 8 && memcmp(p, ole, 8) == 0)
        return stary_office(p, n);
    if (zaczyna(p, n, "{\\rtf"))
        return K1_TYP_RTF;
    if (zaczyna(p, n, "fLaC"))
        return K1_TYP_FLAC;
    return riff(p, n);
}

int k1_dok_typ(const uint8_t *p, size_t n, uint64_t calosc)
{
    int typ;
    if (calosc == 0 || n == 0)
        return K1_TYP_TEKST; /* a new, empty text file (as "Nowy dokument tekstowy" in Windows) */
    if ((typ = po_znaku(p, n)) != 0)
        return typ;
    if (mp4(p, n))
        return K1_TYP_MP4;
    if ((typ = matroska(p, n)) != 0)
        return typ;
    if (vorbis(p, n))
        return K1_TYP_VORBIS;
    if (mp3(p, n))
        return K1_TYP_MP3;
    if (archiwum(p, n))
        return K1_TYP_ARCHIWUM;
    return tekst(p, n, calosc) ? K1_TYP_TEKST : K1_TYP_INNY;
}
