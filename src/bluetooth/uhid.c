/* K1 bluetooth — a node of /dev/uhid (uhid.h). */
#include "uhid.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <linux/input.h>
#include <linux/uhid.h>

#include "hogp.h"

static int pisz(int fd, const struct uhid_event *e, size_t n)
{
    return write(fd, e, n) == (ssize_t)n ? 0 : -1;
}

int uhid_utworz(int fd, const struct pam_wpis *w)
{
    static struct uhid_event e;
    struct uhid_create2_req *c = &e.u.create2;
    memset(&e, 0, sizeof e);
    e.type = UHID_CREATE2;
    memcpy(c->name, "Bluetooth", 10); /* never its own name: the kernel writes this one to the log */
    c->bus = BUS_BLUETOOTH;
    c->vendor = w->producent;
    c->product = w->produkt;
    c->version = w->wersja;
    c->rd_size = w->n_opis;
    memcpy(c->rd_data, w->opis, w->n_opis);
    return pisz(fd, &e, sizeof e);
}

int uhid_raport(int fd, const uint8_t *b, size_t n)
{
    struct {
        uint32_t typ;
        uint16_t n;
        uint8_t b[HID_RAPORT_MAKS];
    } __attribute__((packed)) e = { .typ = UHID_INPUT2, .n = (uint16_t)n };
    _Static_assert(offsetof(struct uhid_event, u.input2.data) == 6, "struct uhid_input2_req");
    if (n > sizeof e.b)
        return -1;
    memcpy(e.b, b, n);
    return write(fd, &e, 6 + n) == (ssize_t)(6 + n) ? 0 : -1;
}

static int rodzaj(uint8_t r)
{
    return r == UHID_FEATURE_REPORT ? HID_CECHA : r == UHID_OUTPUT_REPORT ? HID_WYJSCIE : HID_WEJSCIE;
}

int uhid_czytaj(int fd, struct uhid_prosba *p)
{
    static struct uhid_event e;
    ssize_t n = read(fd, &e, sizeof e);
    if (n < 0)
        return errno == EAGAIN || errno == EINTR ? UHID_NIC : UHID_KONIEC_R;
    if (n < (ssize_t)sizeof e)
        return UHID_KONIEC_R; /* the kernel gives whole events */
    memset(p, 0, sizeof *p);
    switch (e.type) {
    case UHID_OUTPUT:
        if (e.u.output.size > sizeof p->dane)
            return UHID_NIC;
        p->rodzaj = rodzaj(e.u.output.rtype);
        p->n = e.u.output.size;
        memcpy(p->dane, e.u.output.data, p->n);
        return UHID_WYJSCIE_R;
    case UHID_GET_REPORT:
        p->id = e.u.get_report.id;
        p->numer = e.u.get_report.rnum;
        p->rodzaj = rodzaj(e.u.get_report.rtype);
        return UHID_CZYTAJ_R;
    case UHID_SET_REPORT:
        p->id = e.u.set_report.id;
        p->numer = e.u.set_report.rnum;
        p->rodzaj = rodzaj(e.u.set_report.rtype);
        p->n = e.u.set_report.size;
        if (p->n > sizeof p->dane)
            p->n = 0; /* refused: an empty report is no report */
        memcpy(p->dane, e.u.set_report.data, p->n);
        return UHID_USTAW_R;
    default: /* START, STOP, OPEN, CLOSE: the device is as it was */
        return UHID_NIC;
    }
}

void uhid_odpowiedz(int fd, uint32_t id, int ustaw, int blad, const uint8_t *b, size_t n)
{
    static struct uhid_event e;
    memset(&e, 0, sizeof e);
    if (ustaw) {
        e.type = UHID_SET_REPORT_REPLY;
        e.u.set_report_reply.id = id;
        e.u.set_report_reply.err = blad ? EIO : 0;
    } else {
        e.type = UHID_GET_REPORT_REPLY;
        e.u.get_report_reply.id = id;
        e.u.get_report_reply.err = blad ? EIO : 0;
        if (n <= HID_RAPORT_MAKS && b != NULL && !blad) {
            e.u.get_report_reply.size = (uint16_t)n;
            memcpy(e.u.get_report_reply.data, b, n);
        }
    }
    (void)pisz(fd, &e, sizeof e);
}
