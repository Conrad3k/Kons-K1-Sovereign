"""K1 — udawane urządzenie USB dla testów w QEMU (0.32.3, ADR 0130).

QEMU ma urządzenie „usb-redir”: to, co w nim wpięte, opisuje program po drugiej stronie gniazda (protokół usbredir 0.7, spice-space.org
— układ pól z usbredirproto.h biblioteki libusbredirparser). Tu jest najmniejsza druga strona: jedno urządzenie, interfejsy z punktami
bulk i interrupt. Wystarcza, żeby K1 zobaczył sprzęt, którego nie ma w QEMU: „płytę ze sterownikami”, kartę bez sterownika i telefon
z Androidem, który udostępnia internet (RNDIS; usb-net z QEMU ma też drugi tryb i jądro bierze ten drugi), głośnik mono 44,1 kHz.

    -chardev socket,id=udawane,path=PLIK,server=on,wait=off -device usb-redir,chardev=udawane,bus=xhci.0
    u = Usb(PLIK, 0x0bda, 0x1a2b, "DISK", (8, 6, 0x50))   # wpięte; u.odebrane — co K1 wysłał na punkt bulk OUT
    u.wypnij()
    t = Telefon(PLIK); router = k1siec.Router(t); router.wlaczony = True   # ramki K1 dostaje router testowy
"""
import socket
import struct
import threading

HELLO, POLACZONE, INTERFEJSY, PUNKTY = 0, 1, 4, 5
USTAW, PODAJ, STAN_USTAWIENIA, USTAW_ALT, PODAJ_ALT, STAN_ALT = 6, 7, 8, 9, 10, 11
START_INT, STOP_INT, STAN_INT, ANULUJ = 15, 16, 17, 21
STEROWANIE, BULK = 100, 101
MOZLIWOSCI = 1 << 1 | 1 << 4 | 1 << 5 | 1 << 6  # connect_device_version; the rest QEMU needs for xHCI: max_packet_size, 64bits_ids, 32bits_bulk_length
OUT, IN = 0x02, 0x81
P_BULK, P_INT = 2, 3
ANULOWANE, STALL = 1, 4


class Usb:
    """A device is plugged in as long as the object holds the connection. `na_bulk(dane)` → bytes for the next bulk IN,
    None to unplug right after it (as a card that becomes another device does)."""

    def __init__(self, gniazdo, vid, pid, produkt, klasa, na_bulk=None, interfejsy=None):
        """`interfejsy`: [(klasa, [(adres, rodzaj, rozmiar), …]), …]; without it one of `klasa` with a bulk pair."""
        self.vid, self.pid, self.na_bulk = vid, pid, na_bulk
        self.interfejsy = interfejsy or [(klasa, [(IN, P_BULK, 512), (OUT, P_BULK, 512)])]
        self.napisy = ["", "K1 test", produkt]
        self.odebrane, self.odpowiedz, self.wypiete = [], b"", threading.Event()
        self.s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.s.connect(gniazdo)
        self.watek = threading.Thread(target=self._pracuj, daemon=True)
        self.watek.start()

    def wypnij(self):
        try:
            self.s.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.wypiete.wait(5)

    # --- the descriptors ---
    def _urzadzenie(self):
        return struct.pack("<BBHBBBBHHHBBBB", 18, 1, 0x0200, 0, 0, 0, 64, self.vid, self.pid, 0x0200, 1, 2, 0, 1)

    def _ustawienie(self):
        t = b""
        for nr, (klasa, punkty) in enumerate(self.interfejsy):
            t += struct.pack("<BBBBBBBBB", 9, 4, nr, 0, len(punkty), *klasa, 0)
            t += b"".join(struct.pack("<BBBBHB", 7, 5, e, rodz, ile, 9 if rodz == P_INT else 0) for e, rodz, ile in punkty)
        return struct.pack("<BBHBBBBB", 9, 2, 9 + len(t), len(self.interfejsy), 1, 0, 0x80, 50) + t

    def _opis(self, rodzaj, nr):
        if rodzaj == 1:
            return self._urzadzenie()
        if rodzaj == 2:
            return self._ustawienie()
        if rodzaj == 3 and nr < len(self.napisy):
            t = struct.pack("<H", 0x0409) if nr == 0 else self.napisy[nr].encode("utf-16-le")
            return bytes([len(t) + 2, 3]) + t
        return None

    # --- the protocol ---
    def _wyslij(self, typ, nr, tresc):
        self.s.sendall(struct.pack("<III" if typ == HELLO else "<IIQ", typ, len(tresc), nr) + tresc)

    def _czytaj(self, n):
        b = b""
        while len(b) < n:
            c = self.s.recv(n - len(b))
            if not c:
                raise EOFError
            b += c
        return b

    def _przedstaw(self):
        self._wyslij(HELLO, 0, b"k1 test".ljust(64, b"\0") + struct.pack("<I", MOZLIWOSCI))
        klasy = [k for k, _ in self.interfejsy]
        kolumny = [range(len(klasy))] + [[k[i] for k in klasy] for i in range(3)]
        self._wyslij(INTERFEJSY, 0, struct.pack("<I", len(klasy)) + b"".join(bytes(k).ljust(32, b"\0") for k in kolumny))
        typy, co_ile, czyj, rozmiary = [255] * 32, [0] * 32, [0] * 32, [0] * 32
        typy[0] = typy[16] = 0
        rozmiary[0] = rozmiary[16] = 64
        for nr, (_, punkty) in enumerate(self.interfejsy):
            for e, rodz, ile in punkty:
                i = (e & 0x80) >> 3 | e & 15
                typy[i], co_ile[i], czyj[i], rozmiary[i] = rodz, 9 if rodz == P_INT else 0, nr, ile
        self._wyslij(PUNKTY, 0, bytes(typy) + bytes(co_ile) + bytes(czyj) + struct.pack("<32H", *rozmiary))
        self._wyslij(POLACZONE, 0, struct.pack("<BBBBHHH", 2, 0, 0, 0, self.vid, self.pid, 0x0200))

    def _klasowa(self, typ, prosba, dane):
        """A request of the device's class → the answer (b"" to one with data from K1), None: not known."""
        return None if typ & 0x80 else b""

    def _sterowanie(self, nr, b):
        e, prosba, typ, _, wartosc, indeks, dl = struct.unpack("<BBBBHHH", b[:10])
        if typ & 0x60 == 0x20:
            d = self._klasowa(typ, prosba, b[10:])
        else:
            d = self._opis(wartosc >> 8, wartosc & 255) if typ == 0x80 and prosba == 6 else b"\0\0" if typ & 0x9f == 0x80 else None
        stan = STALL if d is None and typ & 0x80 else 0
        d = (d or b"")[:dl] if typ & 0x80 else b""
        self._wyslij(STEROWANIE, nr, struct.pack("<BBBBHHH", e, prosba, typ, stan, wartosc, indeks, len(d) if typ & 0x80 else dl) + d)

    def _bulk(self, nr, b):
        e, _, dl, strumien = struct.unpack("<BBHI", b[:8])
        d = b""
        if e & 0x80:
            d, self.odpowiedz = self.odpowiedz[:dl], b""
        else:
            self.odebrane.append(b[10:])
            self.odpowiedz = self.na_bulk(b[10:]) if self.na_bulk else b""
        self._wyslij(BULK, nr, struct.pack("<BBHIH", e, 0, len(d) if e & 0x80 else dl, strumien, 0) + d)
        if self.odpowiedz is None:
            raise EOFError

    def _anuluj(self, nr):
        pass  # everything is answered at once

    def _pracuj(self):
        try:
            self._przedstaw()
            self._czytaj(struct.unpack("<III", self._czytaj(12))[1])  # QEMU's hello, still with a short header
            while True:
                typ, dl, nr = struct.unpack("<IIQ", self._czytaj(16))
                b = self._czytaj(dl)
                if typ == STEROWANIE:
                    self._sterowanie(nr, b)
                elif typ == BULK:
                    self._bulk(nr, b)
                elif typ in (USTAW, PODAJ):
                    self._wyslij(STAN_USTAWIENIA, nr, b"\0\1")
                elif typ in (USTAW_ALT, PODAJ_ALT):
                    self._wyslij(STAN_ALT, nr, b"\0" + b[:1] + b"\0")
                elif typ in (START_INT, STOP_INT):
                    self._wyslij(STAN_INT, nr, b"\0" + b[:1])
                elif typ == ANULUJ:
                    self._anuluj(nr)
        except (EOFError, OSError):
            pass
        self.s.close()
        self.wypiete.set()


class Glosnik(Usb):
    """A USB speaker (Audio Class 1.0) that K1 cannot play through: one channel, 44.1 kHz. Only its descriptors are real — K1 asks the
    driver for 48 kHz stereo, is refused and never sends it a sample."""

    AC = bytes.fromhex("0924010001" "1e00" "01" "01"      # header: class 1.0, 30 bytes in all, its streaming interface is 1
                       "0c2402" "01" "0101" "00" "01" "0000" "00" "00"  # input terminal 1: the stream from K1, one channel
                       "092403" "02" "0103" "00" "01" "00")            # output terminal 2: a speaker, fed by 1
    AS = bytes.fromhex("072401" "01" "01" "0100"           # streaming interface → terminal 1, PCM
                       "0b2402" "01" "01" "02" "10" "01" "44ac00"       # type I: one channel, 16 bits, one rate: 44 100 Hz
                       "090501" "09" "6400" "01" "0000"     # isochronous, adaptive, OUT 1: 100 bytes each ms
                       "0725010100" "0000")                 # its class part: the rate may be set

    def __init__(self, gniazdo):
        super().__init__(gniazdo, 0x1234, 0x0044, "Mono", None, interfejsy=[((1, 1, 0), []), ((1, 2, 0), [])])

    def _ustawienie(self):
        t = bytes([9, 4, 0, 0, 0, 1, 1, 0, 0]) + self.AC
        t += bytes([9, 4, 1, 0, 0, 1, 2, 0, 0]) + bytes([9, 4, 1, 1, 1, 1, 2, 0, 0]) + self.AS
        return struct.pack("<BBHBBBBB", 9, 2, 9 + len(t), 2, 1, 0, 0x80, 50) + t


class Telefon(Usb):
    """An Android phone with USB tethering on: RNDIS as Android shows it (class e0/01/03), one configuration. Every frame K1
    sends goes to `odpowiadacze` (as in k1siec.SiecTestowa); what they return goes to K1."""

    MAC = bytes.fromhex("5254004b3101")  # k1siec.MAC_K1: the address the phone gives the computer's end

    def __init__(self, gniazdo):
        self.odpowiadacze, self.ramki, self.czekaja, self.rndis = [], [], [], b""
        super().__init__(gniazdo, 0x18d1, 0x4ee3, "Phone", None, interfejsy=[
            ((0xe0, 1, 3), [(0x82, P_INT, 8)]), ((0x0a, 0, 0), [(IN, P_BULK, 512), (0x01, P_BULK, 512)])])

    def _klasowa(self, typ, prosba, dane):
        if typ & 0x80:  # GET_ENCAPSULATED_RESPONSE
            d, self.rndis = self.rndis, b""
            return d
        rodzaj, _, nr, oid = struct.unpack("<IIII", dane[:16].ljust(16, b"\0"))
        if rodzaj == 2:  # INITIALIZE → version 1.0, connectionless, 802.3, one packet of up to 16 KB
            self.rndis = struct.pack("<13I", 0x80000002, 52, nr, 0, 1, 0, 1, 0, 1, 16384, 0, 0, 0)
        elif rodzaj == 4:  # QUERY: the address; the rest is not known
            d = self.MAC if oid == 0x01010101 else b""
            self.rndis = struct.pack("<6I", 0x80000004, 24 + len(d), nr, 0 if d else 0xc00000bb, len(d), 16 if d else 0) + d
        elif rodzaj in (5, 8):  # SET, KEEPALIVE
            self.rndis = struct.pack("<4I", 0x80000000 | rodzaj, 16, nr, 0)
        return b""

    def _bulk(self, nr, b):
        e, _, dl, strumien = struct.unpack("<BBHI", b[:8])
        if e & 0x80:
            self.czekaja.append((nr, strumien))
        else:
            self._wyslij(BULK, nr, struct.pack("<BBHIH", e, 0, dl, strumien, 0))
            rodzaj, _, gdzie, ile = struct.unpack("<IIII", b[10:26].ljust(16, b"\0"))
            if rodzaj == 1:
                ramka = b[18 + gdzie:18 + gdzie + ile]
                self.ramki += [r for o in self.odpowiadacze for r in o(ramka)]
        while self.ramki and self.czekaja:
            (nr, strumien), r = self.czekaja.pop(0), self.ramki.pop(0)
            d = struct.pack("<11I", 1, 44 + len(r), 36, len(r), *[0] * 7) + r
            self._wyslij(BULK, nr, struct.pack("<BBHIH", IN, 0, len(d), strumien, 0) + d)

    def _anuluj(self, nr):
        for i, (n, strumien) in enumerate(self.czekaja):
            if n == nr:
                del self.czekaja[i]
                self._wyslij(BULK, nr, struct.pack("<BBHIH", IN, ANULOWANE, 0, strumien, 0))
                return
