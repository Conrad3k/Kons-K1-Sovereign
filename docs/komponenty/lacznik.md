# Komponent: łącznik (czyta prośby o połączenie i DNS)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście (`test_lacznik`, `test_lacze_lacznika`, `fuzz_lacznik`, `fuzz_vsock`); w QEMU: klatka i awaria w `test-m1.sh`, prawdziwe połączenia w `test-most.sh` |
| **Pliki** | `src/lacznik/main.c` (kanał), `rozmowa.c` (prośby i nazwy, które czekają), `protokoly.c` (SOCKS5, DNS, zgody — czyste); po stronie VMM-a `src/strefa/lacznik_lacze.c`; u nadzorcy `src/nadzorca/laczniki.c`; format `src/wspolne/k1_lacznik.h`, `k1_kom_lacznik.c` |
| **Decyzje** | ADR 0124 (osobny proces), 0043 (droga przez K1), 0066 (zgody wiersza), 0046 (strefa pobierania) |

## Cel
Powiedzieć VMM-owi, dokąd strona chce się połączyć, żeby VMM sam nie czytał obcych bajtów. Cała droga: `raptor-bridge.md`.

## Granica zaufania
Wrogie są obie strony, które czyta: strefa (prośba SOCKS5) i sieć domowa (odpowiedź DNS może wysłać każdy). Sam też może zostać przejęty, więc:
- VMM sprawdza każdą odpowiedź: zakresy pól, numer pytania, liczbę zużytych bajtów, czy pasuje do stanu połączenia;
- nadzorca sprawdza adres po swojemu (D3), bez względu na to, kto go podał;
- jeden łącznik obsługuje jedną strefę i kończy się razem z nią.

Nazw i adresów nie zapisuje w dzienniku, tylko liczby.

## Uprawnienia
| UID | seccomp (poza bazą) | Landlock | cgroup | deskryptory |
|---|---|---|---|---|
| 600 + numer strefy | `getrandom` | brak ścieżek | 8 MiB, 1 proces, `nice` −4 jak VMM | fd 3: kanał do VMM-a; gniazdo UDP połączone z serwerem DNS (od nadzorcy przez VMM); okno wspólnej pamięci tylko do odczytu; 12 deskryptorów |

## Rozmowa z VMM-em
| Komunikat | Kierunek | Znaczenie |
|---|---|---|
| `LACZNIK_OKNO` + fd | VMM → łącznik | okno 128 × 512 bajtów, po jednym miejscu na połączenie; nie może zmienić rozmiaru |
| `LACZNIK_BAJTY` | VMM → łącznik | połączenie, numer pytania, ile bajtów stoi w oknie, powitanie czy prośba |
| `LACZNIK_ODP` | łącznik → VMM | „więcej bajtów”, „powitanie dobre / złe”, adres i port (podany albo znaleziony w DNS), „do K1” (strefa pobierania), odmowa z kodem SOCKS5, „poza listą” |
| `LACZNIK_POTRZEBA` | łącznik → VMM | potrzebne gniazdo DNS; `a` = 1: nowe, bo stare milczy |
| `LACZNIK_DNS` + fd, `LACZNIK_BEZ_DNS` | VMM → łącznik | gniazdo od nadzorcy albo „K1 nie ma sieci” |

- Nowe pytanie o to samo połączenie zastępuje poprzednie.
- Nazwa: dwa pytania DNS po 2,5 s, potem „nie znaleziono” (SOCKS5 kod 4).
- Łącznik, który milczy 12 s, kłamie albo pada, traci kanał. Połączenia czekające na jego odpowiedź dostają błąd, otwarte strony ładują się dalej,
  a następne połączenie dostaje nowy łącznik.
- Strefa bez zgody na sieć uruchamia łącznik dopiero, gdy jej program spróbuje się połączyć, i dostaje odmowę.

## Testy
- `test_lacznik`: SOCKS5, nazwy, odpowiedzi DNS, zgody, komunikaty.
- `test_lacze_lacznika`: obie strony naraz: strona po nazwie i po adresie, bajty w kawałkach, klient, który kończy wcześniej, spóźniona odpowiedź;
  NEGATYWNE: łącznik kłamie, pada, nie rusza; zmiana sieci i brak sieci.
- `fuzz_vsock`: droga pakietu z prawdziwym łącznikiem i z wrogim, który odpowiada, co chce.
- `test-m1.sh`: klatka i próba w klatce, awaria łącznika nie kończy strefy. `test-most.sh`: prawdziwe połączenia i czasy.
