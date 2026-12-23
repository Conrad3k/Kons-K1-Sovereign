/* K1 — the formats written as text told by their content (0.28.7): HTML, SVG and the XML of office programs by the name of
 * the first element, CSV by its even columns, DIF, SYLK, DXF and EPS by their first line. The text may be in any
 * one-byte or UTF-8 encoding (a CSV from a Polish bank is often Windows-1250, which Notatki do not read). Untrusted
 * bytes: nothing is read past `n` (fuzz_dokument.c). See k1_dok_rozp.h. */
#include "k1_dok_rozp.h"
#include "k1_dokument.h"

#define PROBKA 65536 /* this much of the text decides, at most */

static int bialy(uint8_t z)
{
    return z == ' ' || z == '\t' || z == '\r' || z == '\n';
}

/* 1 when p[0..n) starts with `t` (small letters) and ends there: the next character is no letter of a name. */
static int slowo(const uint8_t *p, size_t n, const char *t)
{
    size_t d = strlen(t);
    if (n <= d)
        return 0;
    for (size_t i = 0; i < d; i++)
        if ((p[i] >= 'A' && p[i] <= 'Z' ? p[i] + 32 : p[i]) != t[i])
            return 0;
    return bialy(p[d]) || p[d] == '>' || p[d] == '/';
}

/* Where the text `t` starts in p[0..n), or n. */
static size_t znajdz(const uint8_t *p, size_t n, const char *t)
{
    size_t d = strlen(t);
    for (size_t i = 0; i + d <= n; i++)
        if (p[i] == (uint8_t)t[0] && memcmp(p + i, t, d) == 0)
            return i;
    return n;
}

/* A flat OpenDocument: one XML whose root says the kind of the document, as the "mimetype" of a package does. */
static int plaski_odf(const uint8_t *p, size_t n)
{
    static const struct {
        const char *rodzaj;
        int typ;
    } rodzaje[] = { { "text", K1_TYP_ODT }, { "spreadsheet", K1_TYP_ODS }, { "presentation", K1_TYP_ODP },
                    { "graphics", K1_TYP_ODG } };
    static const char atrybut[] = "office:mimetype=\"application/vnd.oasis.opendocument.";
    size_t koniec = znajdz(p, n, ">"), i = znajdz(p, koniec, atrybut);
    if (i == koniec)
        return K1_TYP_DOKUMENT;
    i += sizeof atrybut - 1;
    for (size_t k = 0; k < sizeof rodzaje / sizeof rodzaje[0]; k++)
        if (k1_zaczyna(p + i, koniec - i, rodzaje[k].rodzaj))
            return rodzaje[k].typ;
    return K1_TYP_DOKUMENT;
}

/* The type by the first element of an XML or HTML text; p[0] is its "<". */
static int po_elemencie(const uint8_t *p, size_t n)
{
    static const struct {
        const char *nazwa; /* small letters */
        int typ;
    } elementy[] = { { "html", K1_TYP_HTML }, { "head", K1_TYP_HTML }, { "body", K1_TYP_HTML }, { "svg", K1_TYP_SVG },
                     { "svg:svg", K1_TYP_SVG }, { "fictionbook", K1_TYP_DOKUMENT }, { "abiword", K1_TYP_DOKUMENT },
                     { "w:worddocument", K1_TYP_DOKUMENT }, { "pkg:package", K1_TYP_DOKUMENT },
                     { "visiodocument", K1_TYP_RYSUNEK } };
    p++;
    n--;
    if (slowo(p, n, "office:document"))
        return plaski_odf(p, n);
    if (slowo(p, n, "workbook")) /* the XML of Excel 2003, not any "Workbook" */
        return znajdz(p, znajdz(p, n, ">"), "urn:schemas-microsoft-com:office:spreadsheet") < znajdz(p, n, ">") ? K1_TYP_ARKUSZ
                                                                                                                  : 0;
    for (size_t i = 0; i < sizeof elementy / sizeof elementy[0]; i++)
        if (slowo(p, n, elementy[i].nazwa))
            return elementy[i].typ;
    return 0;
}

/* XML and HTML: past the declaration, comments and white space to the first element. "<!DOCTYPE html" already tells. */
static int znaczniki(const uint8_t *p, size_t n)
{
    size_t i = 0;
    while (i < n) {
        size_t j;
        if (bialy(p[i]) || (i > 0 && (p[i] == ']' || p[i] == '>'))) { /* "]>": the end of a DOCTYPE with entities */
            i++;
            continue;
        }
        if (p[i] != '<')
            return 0;
        if (k1_zaczyna(p + i, n - i, "<!--"))
            j = znajdz(p + i, n - i, "-->") + 2;
        else if (k1_zaczyna(p + i, n - i, "<?") || k1_zaczyna(p + i, n - i, "<!")) {
            if (slowo(p + i + 2, n - i - 2, "doctype") && n - i > 10 && slowo(p + i + 10, n - i - 10, "html"))
                return K1_TYP_HTML;
            j = znajdz(p + i, n - i, ">");
        } else
            return po_elemencie(p + i, n - i);
        i += j + 1;
    }
    return 0;
}

/* One record of a CSV from p[*i], with the separator `sep`: its separators, without one that only closes the line; -1
 * when it cannot be one (cut off by the end of the sample, a space after a comma — a sentence —, an indented line). */
static int rekord(const uint8_t *p, size_t n, size_t *i, uint8_t sep, int calosc)
{
    int ile = 0, w_cudzyslowie = 0, poczatek = 1;
    if (sep == '\t' && p[*i] == '\t')
        return -1;
    for (; *i < n; (*i)++) {
        uint8_t z = p[*i];
        if (w_cudzyslowie) {
            if (z == '"' && *i + 1 < n && p[*i + 1] == '"')
                (*i)++; /* "" inside a field is one " */
            else if (z == '"')
                w_cudzyslowie = 0;
            continue;
        }
        if (z == '\n')
            break;
        if (z == '\r' && *i + 1 < n && p[*i + 1] == '\n')
            continue;
        if (z == sep) {
            if (sep == ',' && *i + 1 < n && p[*i + 1] == ' ')
                return -1;
            ile++;
        } else if (z == '"' && poczatek) {
            w_cudzyslowie = 1;
        }
        poczatek = z == sep;
    }
    if (w_cudzyslowie || (*i == n && !calosc))
        return -1;
    return poczatek && ile > 0 ? ile - 1 : ile;
}

/* A table as text: every line has the same number of columns — three lines, or two with three columns. */
static int csv(const uint8_t *p, size_t n, int calosc)
{
    static const uint8_t separatory[] = { ';', '\t', ',' };
    for (size_t s = 0; s < sizeof separatory; s++) {
        int wierszy = 0, kolumn = 0;
        for (size_t i = 0; i < n && wierszy < 40; i++) {
            int ile;
            if (p[i] == '\r' || p[i] == '\n') /* the end of the line before, an empty line */
                continue;
            ile = rekord(p, n, &i, separatory[s], calosc);
            if (ile < 0 && i == n && wierszy > 0) /* the last line of the sample is cut */
                break;
            if (ile <= 0 || (wierszy > 0 && ile != kolumn)) {
                wierszy = 0;
                break;
            }
            kolumn = ile;
            wierszy++;
        }
        if (wierszy >= 3 || (wierszy == 2 && kolumn >= 2))
            return 1;
    }
    return 0;
}

/* The line at p[*i..n) is `t`; *i goes past it. */
static int wiersz(const uint8_t *p, size_t n, size_t *i, const char *t)
{
    while (*i < n && p[*i] == ' ')
        (*i)++;
    if (!k1_zaczyna(p + *i, n - *i, t))
        return 0;
    *i += strlen(t);
    if (*i < n && p[*i] == '\r')
        (*i)++;
    return *i < n && p[(*i)++] == '\n';
}

/* The formats with a first line of their own. */
static int po_wierszu(const uint8_t *p, size_t n)
{
    size_t dif = 0, dxf = 0;
    if (wiersz(p, n, &dif, "TABLE") && wiersz(p, n, &dif, "0,1"))
        return K1_TYP_ARKUSZ;
    if (wiersz(p, n, &dxf, "0") && wiersz(p, n, &dxf, "SECTION")) /* AutoCAD */
        return K1_TYP_RYSUNEK;
    if (k1_zaczyna(p, n, "ID;P")) { /* SYLK: its second record too is one capital letter and ";" ("ID;Produkt" is a CSV) */
        size_t i = znajdz(p, n, "\n") + 1;
        if (i + 1 < n && p[i] >= 'A' && p[i] <= 'Z' && p[i + 1] == ';')
            return K1_TYP_ARKUSZ;
    }
    if (k1_zaczyna(p, n, "%!PS-Adobe-") && znajdz(p, n < 64 ? n : 64, " EPSF-") < (n < 64 ? n : 64))
        return K1_TYP_RYSUNEK;
    return 0;
}

int k1_dok_tekstowy(const uint8_t *p, size_t n, uint64_t calosc)
{
    int typ, caly = calosc <= n && n <= PROBKA;
    if (n > PROBKA)
        n = PROBKA;
    if (k1_zaczyna(p, n, "\xef\xbb\xbf"))
        p += 3, n -= 3;
    for (size_t i = 0; i < n; i++)
        if (p[i] < 0x20 && !bialy(p[i]) && p[i] != '\f')
            return 0;
    if ((typ = znaczniki(p, n)) != 0 || (typ = po_wierszu(p, n)) != 0)
        return typ;
    return csv(p, n, caly) ? K1_TYP_CSV : 0;
}
