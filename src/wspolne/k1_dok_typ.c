/* K1 — the type of a file from the first bytes of its content, never from its name (split from k1_dokument.c in
 * 0.28.5, with the documents, films and archives; ADR 0104): pictures, music, films, archives and plain text here, the
 * formats of office programs in k1_dok_biuro.c and k1_dok_tekst.c. skarbiec asks with the first piece of the file (up to
 * 1 MiB), czytnik with its first few KB: a type that only later bytes would tell is then the more general one ("Archiwum
 * ZIP", "Plik"). Untrusted bytes: nothing is read past `n` (fuzz_dokument.c). See k1_dokument.h. */
#include <string.h>

#include "k1_dok_rozp.h"
#include "k1_dokument.h"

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

/* Ogg: the first page of a stream ("OggS", version 0, "the first page" flag) whose first packet is the identification
 * header of Vorbis or Opus. Other Ogg (FLAC, Speex) is a file without a type of music. */
static int ogg(const uint8_t *p, size_t n)
{
    size_t poczatek;
    if (n < 28 || memcmp(p, "OggS", 4) != 0 || p[4] != 0 || (p[5] & 2) == 0 || p[26] == 0)
        return 0;
    poczatek = 27 + (size_t)p[26];
    if (n < poczatek)
        return 0;
    if (k1_zaczyna(p + poczatek, n - poczatek, "\x01vorbis"))
        return K1_TYP_VORBIS;
    return k1_zaczyna(p + poczatek, n - poczatek, "OpusHead") ? K1_TYP_OPUS : 0;
}

/* The box "ftyp" (ISO media): films — MP4, MOV —, music (M4A) and pictures (AVIF, HEIC) start with it, and it names its
 * kind first ("major brand"); a general kind of picture ("mif1") says which one among the kinds that follow. */
static int iso_media(const uint8_t *p, size_t n)
{
    static const struct {
        const char *rodzaj;
        int typ;
    } rodzaje[] = { { "iso", K1_TYP_MP4 },   { "mp4", K1_TYP_MP4 },   { "avc1", K1_TYP_MP4 },  { "M4V", K1_TYP_MP4 },
                    { "qt  ", K1_TYP_MP4 },  { "dash", K1_TYP_MP4 },  { "MSNV", K1_TYP_MP4 },  { "3g", K1_TYP_MP4 },
                    { "f4v", K1_TYP_MP4 },   { "M4A ", K1_TYP_M4A },  { "M4B ", K1_TYP_M4A },  { "avif", K1_TYP_AVIF },
                    { "avis", K1_TYP_AVIF }, { "heic", K1_TYP_HEIC }, { "heix", K1_TYP_HEIC }, { "heim", K1_TYP_HEIC },
                    { "heis", K1_TYP_HEIC }, { "hevc", K1_TYP_HEIC } };
    size_t koniec;
    if (n < 12 || memcmp(p + 4, "ftyp", 4) != 0)
        return 0;
    koniec = k1_zaczyna(p + 8, 4, "mif1") || k1_zaczyna(p + 8, 4, "msf1") ? 64 : 12;
    for (size_t i = 8; i < koniec && i + 4 <= n; i += 4)
        for (size_t r = 0; r < sizeof rodzaje / sizeof rodzaje[0]; r++)
            if (k1_zaczyna(p + i, 4, rodzaje[r].rodzaj) && (i == 8 || rodzaje[r].typ != K1_TYP_MP4))
                return rodzaje[r].typ;
    return 0;
}

/* Matroska and WebM: an EBML header that names one of them (in its first bytes); 0 for neither. */
static int matroska(const uint8_t *p, size_t n)
{
    size_t ile = n < 64 ? n : 64;
    if (n < 4 || memcmp(p, "\x1a\x45\xdf\xa3", 4) != 0)
        return 0;
    for (size_t i = 4; i < ile; i++) {
        if (k1_zaczyna(p + i, ile - i, "webm"))
            return K1_TYP_WEBM;
        if (k1_zaczyna(p + i, ile - i, "matroska"))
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

/* What a RIFF file holds ("CDR" and the version, "CMX1": CorelDRAW). */
static int riff(const uint8_t *p, size_t n)
{
    if (n < 12 || memcmp(p, "RIFF", 4) != 0)
        return 0;
    if (memcmp(p + 8, "WEBP", 4) == 0)
        return K1_TYP_WEBP;
    if (memcmp(p + 8, "WAVE", 4) == 0)
        return K1_TYP_WAV;
    if (memcmp(p + 8, "CDR", 3) == 0 || memcmp(p + 8, "CMX1", 4) == 0)
        return K1_TYP_RYSUNEK;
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
    if (k1_zaczyna(p, n, "GIF87a") || k1_zaczyna(p, n, "GIF89a"))
        return K1_TYP_GIF;
    if (bmp(p, n))
        return K1_TYP_BMP;
    if (k1_zaczyna(p, n, "%PDF-"))
        return K1_TYP_PDF;
    if (k1_zaczyna(p, n, "PK\x03\x04"))
        return k1_dok_zip(p, n);
    if (n >= 8 && memcmp(p, ole, 8) == 0)
        return k1_dok_ole(p, n);
    if (k1_zaczyna(p, n, "{\\rtf"))
        return K1_TYP_RTF;
    if (k1_zaczyna(p, n, "fLaC"))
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
    if ((typ = iso_media(p, n)) != 0 || (typ = matroska(p, n)) != 0 || (typ = ogg(p, n)) != 0)
        return typ;
    if (mp3(p, n))
        return K1_TYP_MP3;
    if (archiwum(p, n))
        return K1_TYP_ARCHIWUM;
    if ((typ = k1_dok_binarny(p, n)) != 0 || (typ = k1_dok_tekstowy(p, n, calosc)) != 0)
        return typ;
    return tekst(p, n, calosc) ? K1_TYP_TEKST : K1_TYP_INNY;
}
