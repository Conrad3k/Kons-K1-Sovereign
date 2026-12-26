/* K1 — host test: an input device as nadzorca sees it in sysfs (src/wspolne/k1_urz_wejscia.c; 0.13.0 step 5, ADR 0060).
 * The bitmaps as the kernel writes them (input_print_bitmap: words of the most significant first, leading zeros cut) —
 * of QEMU's USB keyboard, mouse and tablet, a laptop's touchpad (PS/2, I2C), a power button; then broken ones refused; the USB paths
 * of sysfs against PS/2 and I2C ones; the mark of a device. */
#include <string.h>

#include "k1_test_host.h"
#include "k1_urz_wejscia.h"

/* QEMU "usb-kbd" (input/event of hid-generic): ev 120013, key with letters, the space bar, the LEDs */
static const struct k1_urz_bity KLAWIATURA = { "120013\n", "1000000000007 ff9f207ac14057ff febeffdfffefffff fffffffffffffffe\n",
                                               "0\n", "0\n", "0\n", "0\n" };
/* QEMU "usb-mouse": ev 17 (SYN KEY REL MSC), BTN_LEFT..BTN_MIDDLE at 0x110, rel X Y WHEEL */
static const struct k1_urz_bity MYSZ = { "17\n", "70000 0 0 0 0\n", "103\n", "0\n", "0\n", "0\n" };
/* QEMU "usb-tablet": absolute pointer without fingers (0.30.2: wejscie keeps it) */
static const struct k1_urz_bity TABLET = { "1f\n", "70000 0 0 0 0\n", "100\n", "3\n", "0\n", "0\n" };
/* a drawing tablet with a pen: BTN_TOOL_PEN, BTN_TOUCH, BTN_STYLUS and a mouse's buttons; a gamepad: BTN_SOUTH…, two sticks */
static const struct k1_urz_bity PIORO = { "1b\n", "c01 70000 0 0 0 0\n", "0\n", "1000003\n", "1\n", "0\n" };
static const struct k1_urz_bity PAD_GIER = { "20000b\n", "7cdb000000000000 0 0 0 0\n", "0\n", "3003f\n", "0\n", "0\n" };
/* a touchpad (SynPS/2): ABS_X, ABS_Y, BTN_TOUCH (0x14a), BTN_TOOL_FINGER (0x145), INPUT_PROP_POINTER */
static const struct k1_urz_bity TOUCHPAD = { "b\n", "e520 10000 0 0 0 0\n", "0\n", "660800011000003\n", "5\n", "0\n" };
/* 0.14.8 step 4: a "precision" pad on I2C (hid-multitouch): ev 1b (SYN KEY ABS MSC), BTN_LEFT, BTN_TOOL_FINGER…QUINTTAP,
 * BTN_TOUCH; abs X Y and the slots (MT_SLOT, POSITION_X/Y, TOOL_TYPE, TRACKING_ID); POINTER and BUTTONPAD */
static const struct k1_urz_bity PRECYZYJNY = { "1b\n", "e520 10000 0 0 0 0\n", "0\n", "2e0800000000003\n", "5\n", "0\n" };
/* the same with INPUT_PROP_DIRECT: a touch screen */
static const struct k1_urz_bity EKRAN_DOTYK = { "b\n", "e520 10000 0 0 0 0\n", "0\n", "660800011000003\n", "2\n", "0\n" };
/* the power button: ev 3, KEY_POWER (116) only */
static const struct k1_urz_bity ZASILANIE = { "3\n", "10000000000000 0\n", "0\n", "0\n", "0\n", "0\n" };

/* the lid (ACPI): ev 21 (SYN SW), sw 1 (SW_LID), no key at all */
static const struct k1_urz_bity POKRYWA = { "21\n", "0\n", "0\n", "0\n", "0\n", "1\n" };
/* 0.29.0: "Asus WMI hotkeys" — the power key among many others; a lid's switch on a node with hotkeys */
static const struct k1_urz_bity SKROTY = { "100013\n", "81000003000000 10000000000000 0\n", "0\n", "0\n", "0\n", "0\n" };
static const struct k1_urz_bity POKRYWA_SKROTY = { "23\n", "81000003000000 0\n", "0\n", "0\n", "0\n", "1\n" };

/* 0.29.0 (ADR 0109): the computer's own buttons — nadzorca keeps them */
static void przyciski(void)
{
    struct k1_urz_bity b = ZASILANIE;
    EXPECT(k1_urz_przycisk(&ZASILANIE) && k1_urz_przycisk(&POKRYWA));
    b.key = "4000 0 0\n"; /* KEY_SLEEP (142): the sleep button */
    EXPECT(k1_urz_przycisk(&b));
    b.key = "2000 0 0 0\n"; /* KEY_SUSPEND (205) */
    EXPECT(k1_urz_przycisk(&b));
    /* NEGATIVE: anything a window may want stays with wejscie */
    EXPECT(!k1_urz_przycisk(&KLAWIATURA) && !k1_urz_przycisk(&MYSZ) && !k1_urz_przycisk(&TABLET) && !k1_urz_przycisk(&TOUCHPAD));
    EXPECT(!k1_urz_przycisk(&PRECYZYJNY) && !k1_urz_przycisk(&EKRAN_DOTYK) && !k1_urz_przycisk(&SKROTY) && !k1_urz_przycisk(&POKRYWA_SKROTY));
    b.key = "0\n"; /* no key, no switch */
    EXPECT(!k1_urz_przycisk(&b));
    b.key = "x\n";
    EXPECT(!k1_urz_przycisk(&b));
    b = POKRYWA;
    b.sw = "2\n"; /* SW_TABLET_MODE only */
    EXPECT(!k1_urz_przycisk(&b));
    b.sw = NULL;
    EXPECT(!k1_urz_przycisk(&b));
}

static void bity(void)
{
    EXPECT(k1_urz_bit("120013\n", 1) == 1 && k1_urz_bit("120013\n", 2) == 0 && k1_urz_bit("120013\n", 20) == 1);
    EXPECT(k1_urz_bit("1 0\n", 64) == 1 && k1_urz_bit("1 0\n", 0) == 0 && k1_urz_bit("1 0\n", 700) == 0);
    EXPECT(k1_urz_bit("ffffffffffffffff\n", 63) == 1 && k1_urz_bit("FF", 7) == 1 && k1_urz_bit("0", 0) == 0);
    EXPECT(k1_urz_bit(NULL, 3) == 0);
    /* NEGATIVE: not a bitmap of sysfs */
    EXPECT(k1_urz_bit("", 0) == -1);
    EXPECT(k1_urz_bit("\n", 0) == -1);
    EXPECT(k1_urz_bit("12 x3\n", 0) == -1);
    EXPECT(k1_urz_bit("12  3\n", 0) == -1);
    EXPECT(k1_urz_bit(" 12\n", 0) == -1);
    EXPECT(k1_urz_bit("12 \n", 0) == -1);
    EXPECT(k1_urz_bit("12\n3", 0) == -1);
    EXPECT(k1_urz_bit("1ffffffffffffffff\n", 0) == -1); /* 17 digits */
    char dlugi[33 * 2 + 1];
    for (int i = 0; i < 33; i++)
        dlugi[2 * i] = '1', dlugi[2 * i + 1] = ' ';
    dlugi[65] = '\0';
    EXPECT(k1_urz_bit(dlugi, 0) == -1); /* 33 words */
    dlugi[63] = '\0';
    EXPECT(k1_urz_bit(dlugi, 0) == 1 && k1_urz_bit(dlugi, 31 * 64) == 1); /* 32 words */
}

static void rodzaje(void)
{
    struct k1_urz_bity zle = KLAWIATURA;
    EXPECT(k1_urz_rodzaj(&KLAWIATURA) == K1_URZ_KLAWIATURA);
    EXPECT(k1_urz_rodzaj(&MYSZ) == K1_URZ_MYSZ);
    EXPECT(k1_urz_rodzaj(&TOUCHPAD) == K1_URZ_MYSZ);
    EXPECT(k1_urz_rodzaj(&PRECYZYJNY) == K1_URZ_MYSZ);
    EXPECT(k1_urz_rodzaj(&TABLET) == K1_URZ_MYSZ);
    EXPECT(k1_urz_rodzaj(&PIORO) == K1_URZ_INNE && k1_urz_rodzaj(&PAD_GIER) == K1_URZ_INNE); /* wejscie does not keep them */
    EXPECT(k1_urz_rodzaj(&EKRAN_DOTYK) == K1_URZ_INNE);
    EXPECT(k1_urz_rodzaj(&ZASILANIE) == K1_URZ_INNE);
    /* a keyboard that also moves the pointer (a BadUSB "mouse"): a keyboard for the question */
    zle.rel = "103\n";
    zle.ev = "120017\n";
    EXPECT(k1_urz_rodzaj(&zle) == K1_URZ_KLAWIATURA);
    /* NEGATIVE: no files, broken files — never a keyboard nor a mouse by mistake, "inne" (it still waits on USB) */
    struct k1_urz_bity brak = { NULL, NULL, NULL, NULL, NULL, NULL };
    EXPECT(k1_urz_rodzaj(&brak) == K1_URZ_INNE);
    zle = KLAWIATURA;
    zle.key = "zle\n";
    EXPECT(k1_urz_rodzaj(&zle) == K1_URZ_INNE);
    zle = MYSZ;
    zle.ev = "13\n"; /* EV_REL (bit 2) missing */
    EXPECT(k1_urz_rodzaj(&zle) == K1_URZ_INNE);
}

static void sciezki(void)
{
    EXPECT(k1_urz_na_usb("../../devices/pci0000:00/0000:00:14.0/usb1/1-2/1-2:1.0/0003:046D:C52B.0001/input/input7/event7"));
    EXPECT(k1_urz_na_usb("../../devices/pci0000:00/0000:00:1d.0/usb2/2-1/2-1.4/2-1.4:1.1/0003:0627:0001.0002/input/input9/event9"));
    EXPECT(!k1_urz_na_usb("../../devices/platform/i8042/serio0/input/input3/event3"));
    EXPECT(!k1_urz_na_usb("../../devices/pci0000:00/0000:00:15.1/i2c_designware.1/i2c-1/i2c-ELAN0001:00/0018:04F3:3140.0001/input/input12/event12"));
    /* 0.14.8 step 4: a pad on the I2C of an AMD laptop (ACPI AMDI0010) — built in, never asks */
    EXPECT(!k1_urz_na_usb("../../devices/platform/AMDI0010:01/i2c-1/i2c-ASUE120A:00/0018:04F3:31FB.0001/input/input15/event9"));
    EXPECT(!k1_urz_na_usb("../../devices/LNXSYSTM:00/LNXPWRBN:00/input/input0/event0"));
    EXPECT(!k1_urz_na_usb("../../devices/virtual/input/usbfake/event4")); /* "/usb" without a bus number */
    EXPECT(!k1_urz_na_usb(""));
}

static void numery(void)
{
    EXPECT(k1_urz_numer("../../devices/pci0000:00/0000:00:14.0/usb1/1-2/1-2:1.0/0003:046D:C52B.0001/input/input7/event7") == 7);
    EXPECT(k1_urz_numer("../../devices/platform/i8042/serio0/input/input3/event0") == 3); /* the device's, not the node's */
    EXPECT(k1_urz_numer("../../devices/platform/i8042/serio0/input/input123456789/event31") == 123456789);
    EXPECT(k1_urz_numer("../../devices/platform/x/input/input4/y/input/input12/event2") == 12);
    EXPECT(k1_urz_numer("../../devices/virtual/input/input0/event4") == 0);
    /* NEGATIVE: no number is never a number (nadzorca looks at such a node again later) */
    EXPECT(k1_urz_numer("") == -1);
    EXPECT(k1_urz_numer("../../devices/virtual/input/event4") == -1);
    EXPECT(k1_urz_numer("../../devices/virtual/input/input/event4") == -1);
    EXPECT(k1_urz_numer("../../devices/virtual/input/input7") == -1);
    EXPECT(k1_urz_numer("../../devices/virtual/input/input7x/event4") == -1);
    EXPECT(k1_urz_numer("../../devices/virtual/input/input1234567890/event4") == -1); /* cut nowhere: refused */
}

static void znaki(void)
{
    uint32_t a = k1_urz_znak("0627", "0001", "QEMU QEMU USB Mouse");
    EXPECT(a != 0 && a == k1_urz_znak("0627\n", "0001\n", "QEMU QEMU USB Mouse\n"));
    EXPECT(a != k1_urz_znak("0627", "0001", "QEMU QEMU USB Keyboard"));
    EXPECT(a != k1_urz_znak("0627", "0002", "QEMU QEMU USB Mouse"));
    EXPECT(k1_urz_znak("06", "270001", "QEMU QEMU USB Mouse") != a); /* the parts are separated */
    EXPECT(k1_urz_znak(NULL, NULL, NULL) != 0 && k1_urz_znak("", "", "") != 0);
    char dlugi[300];
    memset(dlugi, 'x', sizeof dlugi - 1);
    dlugi[sizeof dlugi - 1] = '\0';
    EXPECT(k1_urz_znak("1", "2", dlugi) == k1_urz_znak("1", "2", dlugi + 100)); /* the name cut at 128 bytes */
}

int main(void)
{
    bity();
    przyciski();
    rodzaje();
    sciezki();
    numery();
    znaki();
    return K1_TEST_KONIEC("test_urz_wejscia");
}
