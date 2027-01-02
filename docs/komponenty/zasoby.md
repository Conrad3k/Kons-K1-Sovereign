# Aplikacja: Zasoby (`/rdzen/aplikacje/zasoby`, UID 203)

Co robi komputer: procesor, pamięć, sieć, karty graficzne, bateria. Okno 788 × 500. Wszystkie liczby daje nadzorca co sekundę kanałem
tylko do odczytu (`KANAL_ZASOBOW`, fd 4; skąd je bierze: `nadzorca.md`, „Zasoby”). Okno sprawdza nadawcę (UID 0) i każde pole.
Wspólne zasady aplikacji: `aplikacje.md`.

## Okno
Z lewej **plakietki** (jedna tabela `K1_PLAKIETKI`, `plakietki.c`): nazwa, procent („–”, gdy nieznany) i wiersz szczegółów. Pod nimi
czas pracy systemu. Z prawej **panel** wybranej: wiersz tytułu z modelem urządzenia, wykres z ostatniej minuty i szczegóły.

| Plakietka | Panel | Plik |
|---|---|---|
| Procesor | wykorzystanie wszystkich rdzeni, usługi i aplikacje z ich procesorem i pamięcią (najwyżej 10 wierszy, dalej „… i jeszcze n”) | `system.c` |
| Pamięć | wykres, „Kto zajmuje pamięć” (gdy działa jakaś sesja) i usługi | `pamiec.c` |
| Sieć | pobieranie (akcent) i wysyłanie (szara linia), rodzaj i wykorzystanie łącza; cały ruch K1, także sesji | `siec.c` |
| Karta graficzna (przy dwóch: 1 i 2) | obciążenie, taktowanie, pobór mocy, „Czym rysują sesje” | `karta.c` |
| Bateria (gdy jest) | naładowanie, stan, pobór mocy, czas do rozładowania albo naładowania | `system.c` |

- **„Kto zajmuje pamięć”:** jeden pasek na całą pamięć komputera (K1 szary, każda sesja w swoim kolorze, jaśniej — pliki, które K1
  odzyska, gdy będą potrzebne) i wiersze: sesje z „w tym 120 MB do odzyskania”, „K1 i jego aplikacje”, „Wolne”. Dodane dają całość; liczby
  sesji to wszystko, co kosztuje, razem z VMM-em i grafiką (`STREFA_PRZYDZIAL`; jak je czytać: `pamiec.md`). Nazwa sesji to tekst
  użytkownika: nigdy w logu.
- **Skala wykresu sieci:** 1, 2 albo 5 × 10ⁿ od 64 KB/s. Wykorzystanie łącza liczy bardziej obciążony kierunek wobec prędkości łącza.

## Karty graficzne
- Każda karta z urządzeniem PCI ma plakietkę, najwyżej `K1_ZASOBY_KARTY_MAKS`. Pierwsza to karta, którą rysują sesje. Śpiąca karta ma
  „Śpi” zamiast procentu, a „Czy śpi” mówi, co robi i dlaczego (`karta_opis_stanu`).
- **Obciążenie** to część czasu, w której karta pracowała: na i915 — nie spała, na amdgpu — liczyła prośby K1. **Pobór mocy** ma dwie
  linie: karta (licznik RAPL „uncore” — tylko Intel) i cały laptop (z baterii, gdy na niej działa).
- **„Czym rysują sesje”** (`STREFA_KARTA`): wiersz na każdą otwartą sesję z szybką grafiką — „kartą · w 10 s N zgłoszeń pracy karty”,
  „procesorem · …” z powodem albo „nic teraz: okno się nie zmienia”. Okno, które stoi, daje niskie obciążenie, choć sesja rysuje
  kartą; liczby zgłoszeń mówią prawdę.
- Czego karta nie podaje, tego okno nie zgaduje: „Ta karta graficzna nie podaje swojego obciążenia”, „Pobór mocy nieznany…”.

## Nazwy urządzeń (`urzadzenia.c`, `modele.c`)
Nadzorca daje same numery PCI, nazwę zna tylko okno. Karty AMD — z `amdgpu.ids` biblioteki libdrm, po urządzeniu **i rewizji**; Intela —
z `pci_ids` Mesy (`src/zewnetrzne/karty/`, bez zmian). Karta spoza nich ma ogólną nazwę producenta. Karty sieciowe, które K1 zna,
i QEMU są w `K1_MODELE`; inna to producent i numer urządzenia. Procesor — nazwa z CPUID.

## Komunikaty od nadzorcy

| Komunikat | Pola |
|---|---|
| `ZASOBY_SYSTEM`, `ZASOBY_USLUGA` | procesor, pamięć — całość i każda usługa |
| `BATERIA_POMIAR` | procent, pobór mocy, minuty |
| `ZASOBY_KARTY` | jeden na kartę: a — numer 0…e−1, b — producent PCI, c — urządzenie, d — rewizja, e — ile kart |
| `ZASOBY_KARTA` | karta 0: a — obciążenie ‰, b — taktowanie MHz, c — najwyższe MHz, d — pobór mocy mW (−1: nieznane), e — bity sesji, które nią rysują |
| `ZASOBY_KARTA_INNA` | pozostałe: a — numer, b — obciążenie ‰, c — taktowanie, d — najwyższe (−1: nieznane) |
| `ZASOBY_KARTA_STAN` | a — numer, b — `K1_KARTA_STAN_*` (działa, śpi, śpi bez prądu, bez sterownika), c — `K1_KARTA_POW_*` (dlaczego), d = 1: usypianie wyłączone |
| `ZASOBY_SIEC` | a — pobieranie KiB/s, b — wysyłanie KiB/s, c — prędkość łącza Mb/s (0: bez połączenia, −1: nieznana), d — `K1_SIEC_LACZE_*` |
| `ZASOBY_SPRZET` | c, d — producent i urządzenie PCI karty sieciowej, e — bity `K1_SPRZET_SIEC_USB`, `K1_SPRZET_SIEC_WIFI` |
| `STREFA_KARTA`, `STREFA_PRZYDZIAL`, `STREFA_NAZWA` | sesje: praca karty, pamięć, nazwa (`strefa-komunikaty.md`) |

## Testy
`test_modele` (nazwy), `test-m4.sh` (dane od nadzorcy, wykres na zrzucie), `test-wzorce.sh` (wygląd; liczby i wykresy to miejsca
zmienne). Plakietki w opisie ekranu są zakładkami: `q.klik_w("Zasoby", "Sieć", "zakladka")`. Log: „plakietka: <nazwa>”, raz „karta 0 z 2:
1002:1681 rew. c8 — AMD Radeon 680M”, „sieć: pobieranie … KiB/s, wysyłanie … KiB/s, łącze … Mb/s (kabel)”. Obciążenia i poboru mocy
prawdziwej karty QEMU nie pokaże — sprawdza je właściciel na sprzęcie.
