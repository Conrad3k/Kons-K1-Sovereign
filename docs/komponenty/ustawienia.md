# Aplikacja: Ustawienia (`/rdzen/aplikacje/ustawienia`, UID 202)

Okno 720 × 520 z listą sekcji po lewej. Sekcja ma sam tytuł, bez opisu pod nim; treść zaczyna się 32 px niżej (`seg_y()`), a tam,
gdzie są zakładki, stoją one w tym miejscu. Wygląd wnętrz: `docs/WYGLAD.md`, „Ustawienia: sekcje w środku”. Wspólne zasady aplikacji
i tabela kanałów: `aplikacje.md`.

**Ustawienia tylko pokazują i proszą.** Stan przychodzi komunikatami, a zmianę robi właściciel sprawy: ekran, nadzorca, skarbiec,
usługa siec albo usługa dźwięku. Bez któregoś kanału reszta okna działa. `USTAWIENIA_MIEJSCE` od nadzorcy otwiera wskazane miejsce:
tak trafiają tu przyciski z pulpitu („Ustawienia baterii”, „Korektor”, „Ustawienia sieci”) i link z Instalatora.

| Sekcja | Plik | Rozmawia z |
|---|---|---|
| Wygląd | `wyglad.c` | ekran |
| Ekran | `ekran.c` | ekran |
| Bateria (bez baterii: Zasilanie) | `bateria.c`, `bateria_zasilanie.c` | nadzorca |
| Mysz | `mysz.c` | ekran |
| Data i czas | `czas.c` | ekran |
| Hasło | `haslo.c` | skarbiec |
| Powiadomienia | `powiadomienia.c` | ekran |
| Aplikacje | `aplikacje.c`, `aplikacje_sklep.c` | ekran, nadzorca |
| Miejsce | `miejsce.c` | skarbiec |
| Sieć | `siec.c`, `siec_brak.c`, `wifi.c`, `wifi_haslo.c` | nadzorca, siec |
| Bluetooth (tylko z kartą) | `bluetooth.c`, `bluetooth_kod.c` | bluetooth |
| Przeglądarka | `przegladarka.c` | nadzorca |
| Dźwięk | `dzwiek.c`, `mikrofon.c`, `korektor.c`, `przestrzen.c`, `scena.c` | usługa dźwięku |
| Aktualizacje | `aktualizacje.c`, `aktualizacje_siec.c`, `aktualizacje_galaz.c` | nadzorca |
| Informacje | `informacje.c` | nadzorca |

Numery sekcji `S_*` są stałe; log „sekcje na liście: …” mówi testom, które są widoczne.

## Kanały

| fd | Z kim | Co |
|---|---|---|
| 3 | ekran | okno, `USTAW` i stan ustawień, lista trybów (`TRYB` — dostaje ją tylko to okno) |
| 4 | nadzorca, w obie strony (`KANAL_USTAWIEN`) | bateria (`BATERIA`, `BATERIA_HIST`, `BATERIA_ARCH`), energia (`ENERGIA_STAN`, `ENERGIA_USTAW`, `ZASOBY_KARTY`, `ZASOBY_KARTA_STAN`), sieć (`SIEC_STAN`, `SIEC_KARTA`, `SIEC_SZCZEGOLY`, `SIEC_STEROWNIK`, `SIEC_ADRESY`, `SIEC_SZUKAJ`, `WIFI_*`), sesje, aplikacje ze Sklepu, `DZWIEK_KANAL`, `USTAWIENIA_MIEJSCE` |
| 5 | skarbiec | hasło, miejsce |
| 6 | siec, jednokierunkowo | hasło i wybór sieci Wi-Fi |
| 7 | nadzorca (`KANAL_AKTUALIZACJI`) | `INST_*`, aktualizacje przez sieć, `OCHRONA` |

## Wygląd
Motyw jasny i ciemny, tapeta: 5 wariantów z miniaturami, po 4 w rzędzie. Szósty kafelek „Zdjęcie” pojawia się, gdy ekran ma zdjęcie
ustawione w Plikach; samego zdjęcia Ustawienia nie widzą. Pod tapetami **język**: „Polski | English” z nagłówkiem w obu językach
naraz, żeby znalazł go też ktoś, kto nie zna obecnego (`K1_UST_JEZYK`, ADR 0100). Zmiana działa od razu w całym K1; przeglądarka
i aplikacje ze Sklepu biorą język przy następnym otwarciu, a motyw — od razu (ADR 0103).

## Ekran
- Trzy listy rozwijane (`k1_lista`): **„Rozdzielczość”** z trybów ekranu (do 18; „zalecana” to tryb preferowany), **„Odświeżanie”** —
  „Największe (N Hz)” albo jedno z podanych przez kartę, **„Skala”** — „Automatycznie (N %)” i 75–150 %; kroki za duże dla ekranu są
  wyszarzone (ADR 0089). Zmiana działa od razu: `USTAW` z `K1_UST_ROZDZIELCZOSC`, `K1_UST_ODSWIEZANIE`, `K1_UST_SKALA`.
- **„Jasność”** (ADR 0092): suwak 5–100 %, `USTAW` `K1_UST_JASNOSC` przy przeciąganiu; ekran bez podświetlenia — zdanie zamiast suwaka.
- Listę otwartą pierwszą dostaje wskaźnik, kółko i Esc. W teście: `q.wybierz_z_listy("Ustawienia", "Skala", "125 %")`. Log
  „skala: wybrana …, automatyczna … %, obowiązuje … %”, „odświeżanie: wybrane …”, „jasność: N% (suwak)”.

## Mysz
Szybkość myszy, a pod nią **„Gładzik”**: jego własna szybkość i cztery przełączniki — „Stuknięcie klika”, „Treść idzie za palcami”,
„Przewijanie z rozpędem”, „Gesty trzema palcami” (wszystkie domyślnie włączone). To jedno ustawienie `K1_UST_GLADZIK` (ADR 0115), działa
od razu. „Wolno”, „Średnio” i „Szybko” mnożą ruch palca przez 0,8, 1,6 i 2,5 (ruch myszy: przez 0,5, 1 i 2; `predkosc.h` w ekranie).
Część „Gładzik” jest zawsze: ekran nie mówi oknom, czy komputer go ma.

## Data i czas
Przełącznik sekund na górnym pasku (`K1_UST_SEKUNDY`) oraz lista rozwijana **„Strefa czasowa”** (`czas.c`, `k1_lista`, 34 strefy z
`K1_MIASTA` — od zachodu na wschód, domyślnie Warszawa = 0; `K1_UST_STREFA_CZASU` w `K1_OB_USTAWIENIA_RESZTA`). Przy nazwach miast
pokazywane są stałe zakresy względem UTC (np. „UTC+1 / +2” albo „UTC−3”), niezależne od pory roku. Wybór zmienia od razu czas w
całym K1; przeglądarka i aplikacje ze Sklepu dostają nową strefę przy otwarciu. Log „strefa czasowa: <klucz> (<nr>)”.

## Bateria i zasilanie
- Zakładka **„Stan”**: procent, stan, wykres naładowania od uruchomienia z paskiem „zasilacz podłączony”, najniższy poziom, a pod nim
  mały wykres ostatniego wcześniejszego uruchomienia (`BATERIA_ARCH`). Po śnie także wiersz „Ostatni sen” (`bateria_sen.c`, `SEN_STAN`): ile trwał,
  ile ubyło baterii i jaka jego część była w najgłębszym stanie; poniżej 80 % — że coś nie dało komputerowi zasnąć głęboko i że szczegóły są w raporcie.
- Zakładka **„Zasilanie”** (ADR 0096): lista „Plan zasilania” (Automatyczny, Oszczędzanie energii, Zrównoważony, Wysoka wydajność) i co
  plan w mocy robi na tym komputerze. Przy dwóch kartach graficznych także „Druga karta graficzna” (Śpi, gdy nie jest potrzebna /
  Zawsze gotowa) i co każda karta teraz robi — tymi samymi słowami, co w Zasobach (`karta_opis_stanu`).
- Log „zasilanie: plan P, w mocy M, usypianie drugiej karty U, kart N, możliwości F”; po wyborze „zasilanie: <lista> → N”.

## Hasło
Tylko stan („Hasło przy włączaniu: włączone / wyłączone”) i podpowiedź „naciśnij Ctrl+Alt+Del i wybierz „Hasło””. Formularz jest na
ekranie zabezpieczeń (ADR 0061): okno aplikacji nigdy nie prosi o hasło K1.

## Powiadomienia
Przełącznik wszystkich powiadomień (bez nich znika też dzwonek), „Nie przeszkadzać” (to samo co w okienku dzwonka) i lista, co może je
pokazywać: nowa wersja K1 i każda strefa ze zgodą `K1_ZGODA_POWIADOMIENIA` (aplikacja ze Sklepu — gdy jest zainstalowana). Sesje Bank i Prywatna są na start wyłączone, bo treść widać na
ekranie. Zapis: `K1_UST_POWIADOMIENIA` i `K1_UST_POWIAD_STREFY` w ustawieniach ekranu; słucha ich gui (`gui.md`, „Powiadomienia”).

## Aplikacje
- **Otwieranie plików:** każdy typ pliku i jego domyślny program; typy jednej rodziny w jednym wierszu, z najczęstszymi formatami pod nazwą.
  Wiersz, który otwierają co najmniej dwa programy, ma listę rozwijaną; gdy program jest dopiero w Sklepie, wiersz to mówi. Wybór
  to ustawienie ekranu `K1_UST_OTWIERANIE` + typ. Program ze Sklepu, który otwiera ten typ (`K1_OTWIERANIE_STREF`), jest na liście obok
  aplikacji K1, póki jest zainstalowany; to samo pyta Sklep przed instalacją (`sklep.md`). Wiersze przewijają się, gdy się nie
  mieszczą; strona i zakładka otwierają się zawsze od pierwszego wiersza.
- **Ze Sklepu:** zakładka pojawia się z pierwszą zainstalowaną aplikacją. Karta każdej: miejsce, zgody, „Pamięta | Zapomina”, „Szybka
  grafika i filmy”, „Pobrane od razu w Plikach”, „Mikrofon” (tylko ze zgodą), „Usuń…” z „Usuń też dane aplikacji”. Karty przewijają się, gdy się nie mieszczą.
  Więcej: `sklep.md`.

## Miejsce
Miejsce na pliki w K1-DANE (nie pamięć RAM — ta jest w Zasobach): „Wolne: X z Y”, pasek podzielony na części i legenda — foldery stałe,
Kosz, „Strefy” (dyski sesji, które pamiętają), „System”. Suma części to zajęte miejsce; pustych nie ma. Pod nią zapas systemu i liczba
plików z 16 384. Same liczby od skarbca (`SKARB_INFO` → `SKARB_MIEJSCE`, `SKARB_PODZIAL` → `SKARB_CZESC`), odświeżane co 3 s.
Na pendrivie K1 z wolnym miejscem — **„Użyj całego pendrive'a na dane”**: kliknięcie to zgoda, `SKARB_POWIEKSZ` (ADR 0033). Bez
K1-DANE: „Pliki są tylko w pamięci do wyłączenia komputera”.

## Bluetooth
Sekcja jest na liście tylko z kartą Bluetooth. Kanał do usługi `bluetooth` przychodzi od nadzorcy (`BT_KANAL`), po jej restarcie nowy (klient: `k1_bt_klient.c`).
- **Przełącznik** (`BT_USTAW`), „Twoje urządzenia” („Połącz”, „Rozłącz”, „Zapomnij”) i „W pobliżu” („Sparuj”) z listy `BT_URZADZENIE`.
- **Szukanie** trwa, póki sekcja jest na ekranie; wyjście z niej je kończy.
- **Pytanie parowania** (`bluetooth_kod.c`): numer do porównania („Tak, sparuj”, „Nie”) albo do wpisania na klawiaturze. W logu jest
  tylko rodzaj pytania i odpowiedź, nigdy numer ani nazwa.

## Sieć
- **„Wi-Fi”:** przełącznik radia (`WIFI_WLACZ`) i lista sieci w pobliżu (siła sygnału, nazwa, kłódka; najwyżej 6), szukanie przy
  pokazaniu (`WIFI_SZUKAJ`). Kliknięcie rozwija wiersz: pole hasła i „Połącz”, przy zapamiętanej „Zapomnij tę sieć”; złe hasło —
  czerwona ramka i „Złe hasło. Spróbuj jeszcze raz.”. Esc zamyka wiersz, wyjście z sekcji czyści wpisane hasło.
- **Hasło idzie prosto do usługi siec** (fd 6, `KANAL_DO_SIECI`: `WIFI_HASLO`, `WIFI_WYBRANA`, `WIFI_POLACZ`, `WIFI_ZAPOMNIJ`), nie
  przez nadzorcę. Stan wraca w `WIFI_POLACZENIE`.
- **„Karty sieciowe”:** kafelek na każdą kartę (nazwa z tabeli `K1_KARTY_SIECIOWE` albo rodzaj i identyfikator, plakietka stanu; telefon to
  „Telefon: internet przez USB”, karta USB bez sterownika — „Brak sterownika”, druga karta Wi-Fi — „Nieużywana”),
  pod nimi szczegóły karty przewodowej: sterownik, łącze, MAC, adres z maską i routerem.
- **Karta, która nie odpowiada, albo jej brak** (`siec_brak.c`): zamiast listy sieci zdanie, co pomaga, i „Uruchom kartę ponownie”
  (`SIEC_SZUKAJ`; robi to nadzorca — `siec.md`).
- W logu liczby, rodzaje i położenia — nigdy nazwy sieci ani adresy.

## Przeglądarka
- Zakładka na każdą sesję (`STREFA_NAZWA`, `STREFY_STAN`): kropka w jej kolorze i nazwa. Pod zakładkami ustawienia wybranej sesji, każde
  w swoim wierszu z jednym zdaniem opisu; przełącznik włącza kliknięcie w dowolne miejsce wiersza.
- „Zmień nazwę” (do 20 bajtów), „Wyczyść dane…” z pytaniem (`STREFA_WYCZYSC`; nieczynne, gdy sesja jest otwarta albo K1 działa bez K1-DANE).
- **„Pamięta | Zapomina”** (`STREFA_TRWALOSC`), **„Szybka grafika i filmy”** (`STREFA_GRAFIKA`; domyślnie tylko w Ogólnej) i **„Mikrofon”**
  (domyślnie wyłączony; Firefox i tak pyta, ADR 0065) działają od następnego otwarcia sesji. **„Pobrane od razu w Plikach”** (ADR 0104,
  domyślnie włączony) działa od razu; w sesji, która zapomina, jest nieczynny — tam K1 zawsze pyta.
- Wiersz szybkiej grafiki mówi, co umie karta: czy się nadaje (`POSR_KARTA`) i co rozpakowuje z filmów (`FILMY_KARTA`).
- Pod kartą tylko uwagi, które dotyczą: wyłączona wirtualizacja, otwarta sesja, wynik czyszczenia.
- Jeden układ (`uklad()`) dla rysowania i kliknięć. W opisie ekranu zakładka to „Sesja N”, przełączniki „Szybka grafika N”, „Mikrofon N”,
  „Pobrane N”, N = numer strefy; nazwa sesji to tekst użytkownika i ani tam, ani do logu nie trafia.

## Dźwięk
Ustawienia są klientem sterującym usługi dźwięku, jak gui (`k1_dzwiek_klient`; kanał `DZWIEK_KANAL`). Każda zmiana idzie od razu do
usługi; głośność zapamiętuje gui.
- **„Głośność”:** wyjście, które gra (Głośniki albo Słuchawki — wybiera się samo), „Wycisz”, suwak, „Odtwórz próbę”. Pod kreską
  **mikrofon** (`mikrofon.c`, ADR 0065): źródło, „Wycisz mikrofon”, „Poziom mikrofonu” i „Powiedz coś” z paskiem poziomu — sam
  poziom, nigdy dźwięk; próba kończy się drugim kliknięciem, zmianą sekcji albo zamknięciem okna. Pod wyjściem zdanie „Słuchawki przejmują
  dźwięk same…”; gdy podłączona karta USB nie przyjmuje dźwięku K1, zamiast niego stoi powód (`DZWIEK_USB`).
- **„Korektor”** (`korektor.c`): osobno głośniki i słuchawki, gotowe ustawienia jako kafelki, dziesięć pasm 31 Hz–16 kHz po 0,5 dB
  (`DZWIEK_KOREKTOR`).
- **„Kons Spatial Audio”** (`przestrzen.c`, `scena.c`): scena z góry — głowa w środku, pasma jako łuki do przeciągania (kierunek,
  odległość, szerokość), bas jako pierścień. Kafelki scen; przesunięcie pasma robi z niej „Własną”. „Posłuchaj” gra szum po kolei
  w każdym paśmie. Klawiatura: Tab — następne pasmo, strzałki — kierunek i odległość, + / − — szerokość (`DZWIEK_SCENA`).

## Aktualizacje
- **Kafel wersji:** numer, „Zweryfikowano” (manifest działającego miejsca podpisany kluczem K1) i skąd K1 działa; do tego stan TPM
  z `OCHRONA`. Wersja starsza niż generacja w TPM: „Ta wersja K1 jest za stara dla tego komputera: dane są zamknięte do aktualizacji.”
- **Przez sieć** (ADR 0046, `aktualizacja.md`): kiedy sprawdzono, pobieranie w procentach, opis każdej nowszej wersji, „Zainstaluj
  i uruchom ponownie”, „Wróć do poprzedniej wersji (X)” z pytaniem, przełącznik „Sprawdzaj sam”. Pobrana wersja czeka zwłokę
  20 minut (ADR 0056), z „Zainstaluj teraz”.
- **„Gałąź aktualizacji”** (ADR 0090): Główna albo Beta; wybór Bety pyta okienkiem, powrót na Główną — nie.
- **Z pendrive'a K1:** „Zaktualizuj K1 na dysku do Y” z paskiem postępu, dane zostają. Nieudana próba nowej wersji — zdanie
  i „Rozumiem”. Kanał jest ten sam co w Instalatorze (`INST_*`, fd 7), ale nadzorca przyjmuje od Ustawień tylko aktualizację
  i raport (`inst_prawa.c`).
- Log „aktualizacje: <stan> (dysk: X, pendrive: Y); przycisk x,y”.

## Informacje
Wizytówka: wersja, ekran, jądro (`K1_JADRO`), gdzie są dane, „Strefy”. Wiersz **„Bez sterownika”** jest tylko wtedy, gdy K1 nie ma
sterownika do urządzenia, którego użytkownik mógłby szukać (kamera, dźwięk, karta sieciowa…; `SPRZET_BRAK` a — rodzaje `K1_BRAK_*`, b — ile;
`sprzet_brak.c`, ADR 0138); numery urządzeń są w raporcie. Przycisk **„Zapisz raport na pendrive”** (ADR 0059) daje ten sam
raport co tryb ratunkowy: `INST_START` a = `K1_INST_RAPORT`, wynik słowami z `k1_raport_opis`. Wydanie nic nie pisze na port
szeregowy, więc raport to sposób na zgłoszenie błędu.
