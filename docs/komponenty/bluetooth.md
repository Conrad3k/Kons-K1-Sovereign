# Komponent: bluetooth (klawiatury, myszy, słuchawki i głośniki bez kabla)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście (`test_bluetooth_formaty`, `test_bluetooth_hid`, `test_bluetooth_dzwiek`, `fuzz_bluetooth`) i w QEMU z udawaną kartą (`test-bluetooth.sh`); prawdziwe karty i urządzenia — u właściciela |
| **Pliki** | `src/bluetooth/` (każdy plik: `docs/MAPA-KODU.md`); u nadzorcy `src/nadzorca/bluetooth.c`; format `src/wspolne/k1_bt.h`, sprawdzanie `k1_kom_bluetooth.c`; klient dla okien `src/przybornik/k1_bt_klient.c`; pasek `src/gui/bluetooth.c`; Ustawienia `src/aplikacje/ustawienia/bluetooth.c`, `bluetooth_kod.c` |
| **Decyzje** | ADR 0127 |

## Cel
Włączyć radio, sparować urządzenie wskazane przez użytkownika i zrobić z niego klawiaturę, mysz albo wyjście dźwięku K1.

## Granica zaufania
Wszystko, co przychodzi z powietrza, jest wrogie: nazwy, listy usług, opisy klawiatur, raporty, rozmowa ze słuchawkami. Czyta to ta usługa, nigdy
nadzorca. Sama też może zostać przejęta, więc:
- nadzorca otwiera jej tylko kanały z `k1_bt_psm_dobry` i sam ustawia na nich szyfrowanie;
- opis klawiatury przechodzi przez `hid_opis.c`, a jądro dostaje go dopiero potem;
- gui i Ustawienia sprawdzają nazwę jeszcze raz, a w logu nie ma nazw, adresów ani numerów parowania;
- przejęta usługa mogłaby pisać jak klawiatura i słyszeć to, co K1 gra w słuchawkach (R145).

## Uprawnienia
| UID | seccomp (poza bazą) | Landlock | cgroup | deskryptory |
|---|---|---|---|---|
| 115 | `accept4`, `getrandom`, `memfd_create`, `ftruncate`, `getsockopt` (tylko `SO_ERROR` i rozmiar pakietu L2CAP) | brak ścieżek | 16 MiB, 1 proces | fd 3: nadzorca, fd 4: skarbiec; od nadzorcy: sterowanie kartą, trzy gniazda nasłuchu, połączenia, węzły `/dev/uhid`, kanały klientów; 48 deskryptorów |

## Komunikaty
| Komunikat | Kierunek | Znaczenie |
|---|---|---|
| `BT_GNIAZDO` + fd | nadzorca → usługa | sterowanie kartą, gniazdo nasłuchu, połączenie albo węzeł klawiatury |
| `BT_ODMOWA` | nadzorca → usługa | prośba nie wyszła, z numerem błędu |
| `BT_KLIENT` + fd | nadzorca → usługa | nowy klient: gui, Ustawienia albo program testowy, z jego UID-em |
| `BT_PROSBA` | usługa → nadzorca | proszę o połączenie z urządzeniem, o węzeł klawiatury albo o zwolnienie programowej blokady radia |
| `BT_KANAL` + fd | nadzorca → gui, Ustawienia | kanał klienta do usługi (też po jej restarcie) |
| `BT_STAN` | usługa → klient | radio, czy szuka, ile urządzeń na liście, ile połączonych; zaczyna listę |
| `BT_URZADZENIE`, `BT_NAZWA` | usługa → klient | miejsce na liście: adres, rodzaj, stan, wynik ostatniej próby, bateria; nazwa w dwóch częściach |
| `BT_PYTANIE` | usługa → Ustawienia | numer do porównania albo do wpisania na klawiaturze i ile cyfr już wpisano |
| `BT_USTAW` | klient → usługa | radio włączone, szukanie |
| `BT_DZIALAJ` | klient → usługa | połącz, rozłącz; tylko Ustawienia: sparuj, przerwij, zapomnij |
| `BT_ODPOWIEDZ` | Ustawienia → usługa | odpowiedź na pytanie parowania |
| `TEST_BLUETOOTH` | program testowy → nadzorca | kanał klienta dla programu testowego |

Dźwięk idzie komunikatami usługi dźwięku z kierunkiem „wyjście” (`dzwiek.md`).

## Jak działa
- **Start.** Karta zgłasza się chwilę po starcie jądra. Usługa czyta zapamiętane urządzenia ze skarbca, ustawia kartę, oddaje jej klucze i włącza
  radio, jeśli użytkownik go nie wyłączył.
- **Szukanie** trwa tylko, gdy otwarta jest sekcja Bluetooth w Ustawieniach. Na liście są wyłącznie urządzenia, których K1 umie użyć.
- **Parowanie.** Jedno naraz. Zależnie od urządzenia: bez pytania (mysz), porównanie numerów (słuchawki z przyciskiem), numer do wpisania
  (klawiatura). Klucz urządzenia, którego nikt nie wskazał, jest odrzucany, a połączenie zamykane.
- **Klawiatury i myszy.** Klasyczne: profil HID; Low Energy: HID przez GATT z baterią. Węzeł jądra zostaje, gdy urządzenie śpi, i nic na nim nie
  zostaje wciśnięte. Zapamiętane łączą się same.
- **Słuchawki i głośniki.** Profil A2DP, kodek SBC 48 kHz (koder własny, zgodny z FFmpeg w teście ręcznym). Jedna para naraz. Po starcie K1 raz
  próbuje połączyć te używane ostatnio.
- **Pamięć:** do 12 urządzeń w jednym obiekcie skarbca (`pamiec.h`, format `K1BT`).
- **Radio wyłączone klawiszem laptopa** pokazuje się jako „wyłączone przełącznikiem komputera”; K1 co jakiś czas próbuje znowu.

## Testy
- `test_bluetooth_formaty`: rozmowa z jądrem, opisy z powietrza, pamięć urządzeń, komunikaty.
- `test_bluetooth_hid`: opis klawiatury, lista usług, cała rozmowa z udawanym urządzeniem Low Energy (`testy/udawane_hid.h`).
- `test_bluetooth_dzwiek`: rozmowa ze słuchawkami i koder SBC, który sprawdza niezależny dekoder.
- `fuzz_bluetooth`: każdy z czytników na losowych bajtach.
- `test-bluetooth.sh`: udawana karta (`hci_vhci.ko` z `sterowniki-test.img`, ładowany przez `ladowacz` na znak `k1-test-bluetooth`), a wokół niej klawiatura, mysz, słuchawki i obcy telefon (`testy/system/t_bt_*.c`). Parowanie,
  pisanie, ruch, dźwięk, rozłączanie z okienka, ponowny start; NEGATYWNE: „Nie paruj”, telefon poza listą, brak nazw i numerów w logu.
- `test-m1.sh`: klatka i próba w klatce, klient bez prawa do parowania.
