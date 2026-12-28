/* K1 — icon identifiers shared between the service/application tables (src/wspolne/k1_uslugi.c)
 * and the drawing library (src/przybornik/k1_rysuj.h, k1_ikony.c). */
#ifndef K1_IKONY_H
#define K1_IKONY_H

/* Line icons drawn on a 24×24 grid scaled to `rozmiar` px, stroke 1.5 (at 24 px). */
enum k1_ikona {
    K1_IK_ZEGAR = 1,
    K1_IK_NOTATKI,
    K1_IK_USTAWIENIA,
    K1_IK_GLOSNIK,
    K1_IK_ZASILANIE,
    K1_IK_RESTART,
    K1_IK_ZAMKNIJ,
    K1_IK_MINIMALIZUJ,
    K1_IK_KLODKA,
    K1_IK_INFO,
    K1_IK_MYSZ,
    K1_IK_WYGLAD,
    K1_IK_ZASOBY,
    K1_IK_EKRAN,
    K1_IK_BATERIA,
    K1_IK_DYSK, /* Instalator */
    K1_IK_KALKULATOR,
    /* 0.8.0 Pliki (ADR 0029) */
    K1_IK_FOLDER,
    K1_IK_PLIK,
    K1_IK_OBRAZ,
    K1_IK_KOSZ,
    K1_IK_KOSZ_PELNY,
    K1_IK_MUZYKA,
    K1_IK_WIDEO,
    K1_IK_POBRANE,
    K1_IK_W_GORE,
    /* 0.9.0 step 7: the network */
    K1_IK_SIEC,           /* a network plug with its cable (connected; Ustawienia → Sieć) */
    K1_IK_SIEC_BEZ_KABLA, /* the plug alone */
    K1_IK_WIFI,
    K1_IK_PRZEGLADARKA, /* the browser in its zone: 0.10.0 step 2 a globe; 0.25.5 Firefox's own mark (filled) */
    K1_IK_AKTUALIZACJE, /* 0.10.5 step 1 (D1: icon B, turned down): an arrow down in a circle — Ustawienia → Aktualizacje */
    K1_IK_MAKSYMALIZUJ, /* 0.10.5 step 4 (D8): a square — the frame of a zone's window */
    K1_IK_PRZYWROC,     /* two squares: a maximized window back to its size */
    K1_IK_KARTA,        /* 0.10.9 step 6 (D7, the owner's choice: a chip) — a zone draws with the card (its frame's mark) */
    K1_IK_GLOSNIK_CICHO,     /* 0.12.0 step 1: the speaker with one wave (the volume under 50 %) */
    K1_IK_GLOSNIK_WYCISZONY, /* the speaker with a × (muted, or the volume 0) */
    K1_IK_MIKROFON,          /* 0.13.5 step 1 (D2: A): a microphone on its stand — the sign "mikrofon włączony" */
    K1_IK_MIKROFON_WYCISZONY, /* the microphone crossed out (muted) */
    K1_IK_SKLEP,             /* 0.14.0 step 2a: the Sklep — since 0.23.0 a shop front */
    K1_IK_DISCORD,           /* 0.14.0 step 3 (D4, the owner: Discord's own logo) — a filled face with its eyes cut out */
    K1_IK_JASNOSC,           /* 0.23.0: the screen's brightness — a sun */
    /* 0.28.5 (ADR 0104): the files K1 knows besides pictures and music */
    K1_IK_DOKUMENT,          /* a page with a folded corner and lines of text */
    K1_IK_ARKUSZ,            /* the page with a table */
    K1_IK_PREZENTACJA,       /* a board on its stand with a chart */
    K1_IK_ARCHIWUM,          /* a box with its lid */
    K1_IK_LIBREOFFICE,       /* LibreOffice's own mark: a page with its corner turned */
    K1_IK_RYSUNEK,           /* 0.28.7: the page with shapes — a drawing (SVG, Visio, CorelDRAW…) */
    K1_IK_SEN,               /* 0.29.0: a crescent moon — "Uśpij" */
    K1_IK_WYSUN,             /* 0.30.0: a triangle over a line — "Wysuń" beside a USB stick */
    K1_IK_BLUETOOTH,         /* 0.31.5 (ADR 0127): Bluetooth's rune */
    K1_IK_KLAWIATURA,        /* the devices on its list: a keyboard … */
    K1_IK_SLUCHAWKI,         /* … headphones (the mouse and the speaker were here) */
    K1_IK_DZWONEK,           /* 0.32.0 (ADR 0128): a bell — the notifications */
    K1_IK_DZWONEK_CISZA,     /* the bell crossed out: "Nie przeszkadzać" */
    K1_IK_SPOTIFY,           /* 0.32.6: Spotify's own mark: its three waves (the green circle is the application's) */
};

#endif
