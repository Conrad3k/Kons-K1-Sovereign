/* K1 — NTFS: the records of the MFT, their attributes and the clusters of a file. See k1_ntfs.h.
 * Source of the layout: Linux fs/ntfs/layout.h (struct MFT_RECORD, ATTR_RECORD, ATTR_LIST_ENTRY) and its runlist.c. */
#include <string.h>

#include "k1_bajty.h"
#include "k1_ntfs.h"

#define A_LISTA 0x20u
#define A_KONIEC 0xffffffffu
#define A_DANE 0x80u
#define F_KOMPRESJA 0x00ffu
#define F_SZYFR 0x4000u
#define NR_REKORDU 0xffffffffffffull /* a reference: the record's number, then its sequence number */

/* Every 512 bytes of a record end with a mark; the bytes that belong there are kept at its start. */
int ntfs_poprawki(uint8_t *b, uint32_t n, const char znak[4])
{
    uint32_t od = k1_c16(b + 4), ile = k1_c16(b + 6);
    if (memcmp(b, znak, 4) != 0 || ile != n / 512 + 1 || (od & 1) || od < 8 || od + ile * 2 > 510)
        return NOSNIK_BLAD_USZKODZONY;
    for (uint32_t i = 1; i < ile; i++) {
        uint8_t *k = b + i * 512 - 2;
        if (k[0] != b[od] || k[1] != b[od + 1])
            return NOSNIK_BLAD_USZKODZONY; /* half of it was written */
        k[0] = b[od + 2 * i];
        k[1] = b[od + 2 * i + 1];
    }
    return 0;
}

int ntfs_rekord(struct ntfs *f, uint64_t nr, uint8_t *b)
{
    int r = nr >= f->mft.rozmiar / f->rekord ? NOSNIK_BLAD_USZKODZONY
                                             : ntfs_strumien_czytaj(f, &f->mft, nr * f->rekord, b, f->rekord);
    if (r == 0)
        r = ntfs_poprawki(b, f->rekord, "FILE");
    if (r == 0 && (!(k1_c16(b + 22) & 1) || k1_c16(b + 20) < 42 || k1_c16(b + 20) >= f->rekord))
        r = NOSNIK_BLAD_USZKODZONY; /* not in use */
    return r;
}

/* The attribute after `a` (NULL: the first) in record `b`, wholly inside it; NULL at the end. */
static const uint8_t *atrybut(const struct ntfs *f, const uint8_t *b, const uint8_t *a)
{
    uint32_t od = a == NULL ? k1_c16(b + 20) : (uint32_t)(a - b) + k1_c32(a + 4), dl;
    if (od > f->rekord - 24 || k1_c32(b + od) == A_KONIEC)
        return NULL;
    dl = k1_c32(b + od + 4);
    if (dl < 24 || dl % 8 != 0 || dl > f->rekord - od || (b[od + 8] != 0 && dl < 64))
        return NULL;
    return b + od;
}

/* The name of the attribute is "$I30" (`indeks`) / it has none. */
static int nazwa_dobra(const uint8_t *a, int indeks)
{
    static const uint8_t i30[8] = { '$', 0, 'I', 0, '3', 0, '0', 0 };
    uint32_t od = k1_c16(a + 10), dl = k1_c32(a + 4);
    if (!indeks)
        return a[9] == 0;
    return a[9] == 4 && od <= dl - 8 && memcmp(a + od, i30, 8) == 0;
}

const uint8_t *ntfs_wartosc(const struct ntfs *f, const uint8_t *b, uint32_t typ, uint32_t *dl)
{
    for (const uint8_t *a = atrybut(f, b, NULL); a != NULL; a = atrybut(f, b, a)) {
        uint32_t od = k1_c16(a + 20), cale = k1_c32(a + 4);
        if (k1_c32(a) != typ || a[8] != 0)
            continue;
        *dl = k1_c32(a + 16);
        return od <= cale && *dl <= cale - od ? a + od : NULL;
    }
    return NULL;
}

/* One run of a list at p..koniec: how long, how far from the previous one (`dziura`: no place at all). The bytes it took, 0
 * at the end of the list, -1 when it is damaged. */
static int przebieg(const uint8_t *p, const uint8_t *koniec, uint64_t *ile, int64_t *skok, int *dziura)
{
    int nl, no;
    uint64_t v;
    if (p >= koniec || p[0] == 0)
        return 0;
    nl = p[0] & 15;
    no = p[0] >> 4;
    if (nl < 1 || nl > 8 || no > 8 || koniec - p < 1 + nl + no)
        return -1;
    *ile = k1_c_le(p + 1, nl);
    v = k1_c_le(p + 1 + nl, no);
    if (no > 0 && no < 8 && (p[nl + no] & 0x80))
        v |= ~0ull << (8 * no); /* a signed number */
    memcpy(skok, &v, sizeof v);
    *dziura = no == 0;
    return *ile == 0 || *ile > INT64_MAX ? -1 : 1 + nl + no;
}

/* The runs of attribute `a` from cluster s->do_ of the file on, as many as fit, into the window. 1: it goes on past the
 * window, 0: all of the attribute is in it. */
static int runy(const struct ntfs *f, struct ntfs_strumien *s, const uint8_t *a)
{
    const uint8_t *p = a + k1_c16(a + 32), *koniec = a + k1_c32(a + 4);
    uint64_t vcn = k1_c64(a + 16), ostatni = k1_c64(a + 24), ile;
    int64_t skok, lcn = 0;
    int r, dziura;
    if (p > koniec)
        return NOSNIK_BLAD_USZKODZONY;
    while ((r = przebieg(p, koniec, &ile, &skok, &dziura)) > 0) {
        p += r;
        if (!dziura && __builtin_add_overflow(lcn, skok, &lcn))
            return NOSNIK_BLAD_USZKODZONY;
        if ((!dziura && (lcn < 0 || (uint64_t)lcn >= f->klastrow || ile > f->klastrow - (uint64_t)lcn)) ||
            ile > INT64_MAX - vcn || vcn > INT64_MAX - ile)
            return NOSNIK_BLAD_USZKODZONY;
        if (vcn + ile > s->do_) { /* a run already passed is skipped */
            if (vcn > s->do_ || s->n == NTFS_PRZEBIEGOW)
                return s->n == NTFS_PRZEBIEGOW ? 1 : NOSNIK_BLAD_USZKODZONY; /* a gap in the file */
            s->p[s->n++] = (struct ntfs_przebieg){ vcn, ile, dziura ? NTFS_DZIURA : (uint64_t)lcn };
            s->do_ = vcn + ile;
        }
        vcn += ile;
    }
    return r < 0 || (ostatni != UINT64_MAX && vcn != ostatni + 1) ? NOSNIK_BLAD_USZKODZONY : 0;
}

/* What the first part of an attribute says of the whole: its size, or its bytes when they are in the record. */
static int poczatek(struct ntfs *f, struct ntfs_strumien *s, const uint8_t *a)
{
    uint32_t dl = k1_c32(a + 4), od = k1_c16(a + 20), flagi = k1_c16(a + 12);
    s->windows = s->typ == A_DANE && (flagi & (F_KOMPRESJA | F_SZYFR)) != 0; /* a folder: only what its new files are */
    s->maly = a[8] == 0;
    if (s->maly) {
        s->rozmiar = s->zapisane = k1_c32(a + 16);
        if (od > dl || s->rozmiar > dl - od || s->rozmiar > sizeof s->b)
            return NOSNIK_BLAD_USZKODZONY;
        memcpy(s->b, a + od, (size_t)s->rozmiar);
        return 0;
    }
    s->rozmiar = k1_c64(a + 48);
    s->zapisane = k1_c64(a + 56);
    if (k1_c64(a + 16) != 0 || s->rozmiar > INT64_MAX || s->zapisane > s->rozmiar ||
        (s->rozmiar / f->klaster > f->klastrow && !(flagi & 0x8000))) /* over the volume: only with holes */
        return NOSNIK_BLAD_USZKODZONY;
    return 0;
}

/* The attribute of stream `s` in record `b`, its part that starts at cluster `vcn`; NULL when it is not there. */
static const uint8_t *czesc(const struct ntfs *f, const struct ntfs_strumien *s, const uint8_t *b, uint64_t vcn)
{
    for (const uint8_t *a = atrybut(f, b, NULL); a != NULL; a = atrybut(f, b, a))
        if (k1_c32(a) == s->typ && nazwa_dobra(a, s->indeks) && (a[8] == 0 ? vcn == 0 : k1_c64(a + 16) == vcn))
            return a;
    return NULL;
}

/* ---- a file whose attributes do not fit one record ---- */

static uint8_t lista[NTFS_LISTA_MAKS];
static struct ntfs_strumien lista_s;

/* The list of the file's parts from record `b`: its length, 0 when it has none, or NOSNIK_BLAD_*. */
static int32_t lista_czytaj(struct ntfs *f, const uint8_t *b)
{
    const uint8_t *a = NULL;
    int r;
    memset(&lista_s, 0, offsetof(struct ntfs_strumien, b));
    lista_s.typ = A_LISTA;
    lista_s.n = 0;
    lista_s.od = lista_s.do_ = 0;
    if ((a = czesc(f, &lista_s, b, 0)) == NULL)
        return 0;
    if ((r = poczatek(f, &lista_s, a)) != 0 || (!lista_s.maly && (r = runy(f, &lista_s, a)) != 0))
        return r > 0 ? NOSNIK_BLAD_USZKODZONY : r;
    if (lista_s.rozmiar > sizeof lista || lista_s.windows)
        return NOSNIK_BLAD_USZKODZONY;
    r = ntfs_strumien_czytaj(f, &lista_s, 0, lista, (uint32_t)lista_s.rozmiar);
    return r != 0 ? r : (int32_t)lista_s.rozmiar;
}

/* The entry of the list for the part of `s` that holds cluster `vcn`: the last one that starts at or before it. */
static const uint8_t *z_listy(const struct ntfs_strumien *s, int32_t dl, uint64_t vcn)
{
    const uint8_t *jest = NULL;
    for (int32_t od = 0; od + 26 <= dl;) {
        const uint8_t *e = lista + od;
        int32_t n = k1_c16(e + 4);
        static const uint8_t i30[8] = { '$', 0, 'I', 0, '3', 0, '0', 0 };
        if (n < 26 || n > dl - od)
            break;
        if (k1_c32(e) == s->typ && k1_c64(e + 8) <= vcn &&
            (s->indeks ? e[6] == 4 && e[7] + 8 <= n && memcmp(e + e[7], i30, 8) == 0 : e[6] == 0) &&
            (jest == NULL || k1_c64(e + 8) >= k1_c64(jest + 8)))
            jest = e;
        od += n;
    }
    return jest;
}

/* The window of runs from cluster `vcn` of the file on. `od_nowa`: the stream is only being opened. */
static int okno(struct ntfs *f, struct ntfs_strumien *s, uint64_t vcn, int od_nowa)
{
    static uint8_t b[NTFS_REKORD_MAKS], c[NTFS_REKORD_MAKS];
    const uint8_t *a, *e;
    int32_t dl;
    int r = ntfs_rekord(f, s->rekord, b);
    s->n = 0;
    s->od = s->do_ = vcn;
    if (r != 0)
        return r;
    if ((dl = lista_czytaj(f, b)) < 0)
        return dl;
    if (dl == 0) { /* everything in one record */
        if ((a = czesc(f, s, b, 0)) == NULL)
            return NOSNIK_BLAD_FORMAT;
        if (od_nowa && (r = poczatek(f, s, a)) != 0)
            return r;
        r = s->maly || s->windows ? 0 : runy(f, s, a);
        return r > 0 ? 0 : r;
    }
    while ((e = z_listy(s, dl, s->do_)) != NULL && s->n < NTFS_PRZEBIEGOW) {
        uint64_t od = k1_c64(e + 8), przed = s->do_;
        if ((r = ntfs_rekord(f, k1_c64(e + 16) & NR_REKORDU, c)) != 0)
            return r;
        if ((a = czesc(f, s, c, od)) == NULL)
            return NOSNIK_BLAD_USZKODZONY;
        if (od_nowa && s->n == 0 && (r = od != 0 ? NOSNIK_BLAD_USZKODZONY : poczatek(f, s, a)) != 0)
            return r;
        if (s->maly || s->windows)
            return 0;
        if ((r = runy(f, s, a)) != 0)
            return r > 0 ? 0 : r;
        if (s->do_ == przed) /* the last part: nothing after it */
            break;
    }
    return od_nowa && e == NULL && s->n == 0 ? NOSNIK_BLAD_FORMAT : 0;
}

int ntfs_strumien_otworz(struct ntfs *f, struct ntfs_strumien *s, uint64_t rekord, uint32_t typ, int indeks)
{
    memset(s, 0, offsetof(struct ntfs_strumien, b));
    s->rekord = rekord;
    s->typ = typ;
    s->indeks = indeks;
    return okno(f, s, 0, 1);
}

int ntfs_mft_otworz(struct ntfs *f, uint64_t lcn)
{
    static uint8_t b[NTFS_REKORD_MAKS], c[NTFS_REKORD_MAKS];
    struct ntfs_strumien *s = &f->mft;
    const uint8_t *a, *e;
    int32_t dl;
    int r = lcn >= f->klastrow ? NOSNIK_BLAD_FORMAT : k1_nosnik_czytaj(&f->n, f->start + lcn * f->klaster, b, f->rekord);
    memset(s, 0, offsetof(struct ntfs_strumien, b));
    s->typ = A_DANE;
    if (r != 0 || (r = ntfs_poprawki(b, f->rekord, "FILE")) != 0)
        return r;
    if (k1_c16(b + 20) >= f->rekord || (a = czesc(f, s, b, 0)) == NULL || (r = poczatek(f, s, a)) != 0 || s->maly ||
        s->windows || (r = runy(f, s, a)) < 0)
        return r != 0 ? r : NOSNIK_BLAD_USZKODZONY;
    if ((dl = lista_czytaj(f, b)) < 0)
        return dl;
    while (r == 0 && dl > 0 && (e = z_listy(s, dl, s->do_)) != NULL) { /* a much fragmented one: its further parts */
        uint64_t od = k1_c64(e + 8), przed = s->do_;
        if (od == 0 || od != przed)
            break;
        if ((r = ntfs_rekord(f, k1_c64(e + 16) & NR_REKORDU, c)) != 0)
            return r;
        if ((a = czesc(f, s, c, od)) == NULL || (r = runy(f, s, a)) < 0 || s->do_ == przed)
            return NOSNIK_BLAD_USZKODZONY;
    }
    return 0;
}

/* The run that holds cluster `vcn` of the file, reading the next window when it is not in this one. */
static const struct ntfs_przebieg *run(struct ntfs *f, struct ntfs_strumien *s, uint64_t vcn, int *r)
{
    int a = 0, b;
    if ((vcn < s->od || vcn >= s->do_) && (s == &f->mft || s == &lista_s || (*r = okno(f, s, vcn, 0)) != 0 ||
                                           vcn < s->od || vcn >= s->do_)) {
        if (*r == 0)
            *r = NOSNIK_BLAD_USZKODZONY;
        return NULL;
    }
    b = s->n - 1;
    while (a < b) { /* the last run that starts at or before it */
        int m = (a + b + 1) / 2;
        if (s->p[m].vcn <= vcn)
            a = m;
        else
            b = m - 1;
    }
    return &s->p[a];
}

int ntfs_strumien_czytaj(struct ntfs *f, struct ntfs_strumien *s, uint64_t od, void *buf, uint32_t n)
{
    uint8_t *cel = buf;
    if (s->windows)
        return NOSNIK_BLAD_WINDOWS;
    if (od > s->rozmiar || n > s->rozmiar - od)
        return NOSNIK_BLAD_USZKODZONY;
    if (s->maly) {
        memcpy(cel, s->b + od, n);
        return 0;
    }
    while (n > 0) {
        const struct ntfs_przebieg *p;
        uint64_t w, jest;
        uint32_t ile;
        int r = 0;
        if (od >= s->zapisane) { /* never written */
            memset(cel, 0, n);
            return 0;
        }
        if ((p = run(f, s, od / f->klaster, &r)) == NULL)
            return r;
        w = od - p->vcn * f->klaster;
        jest = p->ile > UINT64_MAX / f->klaster ? UINT64_MAX - w : p->ile * f->klaster - w; /* to the end of the run */
        jest = jest < s->zapisane - od ? jest : s->zapisane - od;
        ile = jest < n ? (uint32_t)jest : n;
        if (p->lcn == NTFS_DZIURA)
            memset(cel, 0, ile);
        else if ((r = k1_nosnik_czytaj(&f->n, f->start + p->lcn * f->klaster + w, cel, ile)) != 0)
            return r;
        cel += ile;
        od += ile;
        n -= ile;
    }
    return 0;
}
