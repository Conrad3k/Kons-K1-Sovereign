# Komponent: gui — powłoka pulpitu (`/rdzen/system/gui`)

| | |
|---|---|
| **Status** | PRZETESTOWANE — `scripts/test-m4.sh`, `test-m5.sh`, `test-wzorce.sh`, `test-skala.sh`, testy w systemie, `test_rozmieszczenie` z fuzzingiem |
| **Kod** | `src/gui/` — moduł na część pulpitu (tabela niżej; wspólne w `gui.h`), przybornik `src/przybornik/` |
| **Decyzje** | ADR 0007 (klatka), 0008 (pulpit), 0009 (czcionki), 0026 i 0028 (ikony, menu, rozmieszczenie), 0045 (opis ekranu), 0052 (pliki między oknami), 0061 (ekran zabezpieczeń), 0089 (skala), 0100 (języki), 0101 (ekran powitalny), 0109 (uśpienie), 0111 („Twój komputer”); wygląd: `docs/WYGLAD.md` |

## Cel
Rysuje pulpit i jego panele i obsługuje je myszą i klawiaturą: tapetę pokrywa warstwa ikon, na górze i na dole są paski, a menu
i okienka otwierają się nad oknami. Okien aplikacji nie widzi — składa je ekran.

| Część | Moduły |
|---|---|
| start, pętla, ułożenie paneli, lista okien | `main.c`, `okna.c` |
| ikony na pulpicie, rozmieszczenie | `pulpit.c`, `pulpit_siatka.c`, `pulpit_zazn.c`, `pliki.c`, `rozmieszczenie.c` (reguły, bez rysowania), `zapis.c` (skarbiec) |
| paski i menu | `pasek_dolny.c`, `pasek_gorny.c`, `menu_start.c`, `kontekst.c` (menu pod prawym przyciskiem i okienka) |
| okienka górnego paska | `siec.c`, `bluetooth.c`, `bateria.c`, `jasnosc.c`, `dzwiek.c`, `mikrofon.c` |
| sesje i aplikacje w strefach | `sesje.c`, `sklep.c`, `pamiec.c`, `pobranie.c` |
| ekran powitalny przy starcie z pendrive'a | `powitanie.c`, `powitanie_rys.c` i `powitanie_komp.c` (układ i rysowanie, bez kanałów) |
| „Uśpij” i co się stało, gdy komputer nie zasnął | `sen.c` |
| powiadomienia | `powiadomienia.c`, `powiad_lista.c` (lista, bez rysowania), `pigulki.c`, `dzwonek.c`, `aktualizacja.c` (nowa wersja K1) |
| okienka od K1 | `wersja.c`, `ochrona.c` |
| Alt+Tab, Ctrl+Alt+Del | `przelacznik.c`, `zabezpieczenia.c`, `haslo.c` |
| trzy palce na gładziku | `gesty.c` |

## Ekran powitalny (ADR 0101)
Pierwszy start z pendrive'a albo płyty zaczyna się od karty na środku zamiast pulpitu. Nadzorca mówi o nośniku w `POWITANIE`,
pierwszym komunikacie na fd 5; gui pokazuje kartę, gdy nośnikiem jest pendrive albo płyta, a skarbiec nie ma jeszcze zapisanego
rozmieszczenia ikon.
- **Kroki:** język → motyw → „Twój komputer” → „Zainstaluj K1” albo „Używaj z pendrive'a” → zdanie, że K1 można zainstalować w każdej chwili. Język
  i motyw to `USTAW` do ekranu: działają od razu i zostają. Koniec ekranu zapisuje rozmieszczenie, więc karta pokazuje się raz.
- **Na komputerze, który ma już K1** (ADR 0106; `POWITANIE` c = 1 przy pierwszym starcie pendrive'a), krok wyboru mówi „Na tym
  komputerze jest już K1”: „Zainstaluj od nowa” albo — zaznaczone — „Użyj K1 z tego komputera”. To drugie wysyła `POWITANIE_DYSK`:
  nadzorca zamyka sesję i otwiera ją z magazynem na dysku (z hasłem, jeśli jest), bez drugiego powitania.
  Tak samo mówi płyta, gdy K1 na dysku nie był jeszcze używany (zwykle: świeża instalacja, a płyta została w napędzie); „Użyj K1
  z tego komputera” uruchamia wtedy komputer ponownie, już z dysku (`efi_wpis_nastepny`).
- **„Twój komputer”** (`powitanie_komp.c`, ADR 0111): najpierw jedno zdanie — start bez UEFI (K1 zainstalowany na dysku by nie wystartował),
  wyłączona wirtualizacja albo szybka grafika: tak, nie, „sprawdzam” — potem spis: procesor, pamięć (poniżej 2 GB z dopiskiem „za mało”), karty graficzne, dyski, sieć, Secure Boot i TPM. gui prosi o niego `KOMPUTER` a = 1 (koniec powitania: 0), nadzorca
  odpowiada liczbami (`ZASOBY_KARTY`, `ZASOBY_SPRZET`, `KOMPUTER`), nazwy są z tabeli Zasobów (`modele.c`), a procesor mówi swoją sam.
- **Instalator w miejscu karty:** `URUCHOM` z b = 1. Okno Instalatora staje na środku i nie da się go przesunąć ani zminimalizować;
  jego zamknięcie albo „Wróć” oddaje kartę. gui samo nic nie zapisuje na dysk.
- **Klawiatura:** `KLAWISZE_PULPITU` a = 1 — póki żadne okno nie ma fokusu, ekran daje klawisze warstwie pulpitu (strzałki wybierają,
  Enter — dalej, Esc albo Backspace — wstecz). Super i Alt+Tab nic nie robią, Ctrl+Alt+Del działa jak zawsze.
- **W tym czasie** nie ma pasków, ikon ani okienek; to, co czekało (np. „Ustaw hasło”), pokazuje się po zakończeniu.
- **Animacje:** wejście karty raz, przejście w bok między krokami. W spoczynku nic się nie rysuje.
- W opisie ekranu to panel „Powitanie”; log „powitanie: <krok>, wybór N, …”. Obraz bez maszyny: `podglad_powitania`.

## Pulpit z ikonami
- **Siatka** 84 × 92 od lewego górnego rogu, kolumnami. Kliknięcie zaznacza, podwójne otwiera, przeciągnięcie przenosi (zajęta komórka
  — zamiana miejsc). Przy pierwszym starcie: Kosz, aplikacje z kolumną `pasek` i Przeglądarka.
- **Wiele naraz** (`pulpit_zazn.c`): ramka od pustego miejsca, Ctrl+klik. Zaznaczone przesuwają się razem — wszystkie o tyle samo
  komórek albo żadna.
- **Pliki** (`pliki.c`): folder Pulpit ze skarbca. Plik otwiera się w domyślnej aplikacji, folder i Kosz w Plikach. Typ bez aplikacji —
  komunikat przy ikonie i „Pokaż w Plikach”. Gdy plików jest więcej niż miejsc (albo 96 ikon), ostatnia komórka to „Jeszcze n”.
- **Przeciąganie plików:** ta sama tabela reguł co w Plikach (`k1_przeciaganie`), z pytaniem przed Koszem i przy zajętej nazwie. Między
  oknami prowadzi ekran (ADR 0052): `PRZECIAGANIE_GDZIE`, `PRZECIAGANIE_KONIEC`, `UPUSZCZANIE`; pulpit mówi tylko, gdzie upuszczono
  (`PRZECIAGANIE_CEL`), a przenoszą albo kopiują Pliki. Plik upuszczony na okno sesji — `DOK_DO_STREFY`.
- **Menu pod prawym przyciskiem** (`k1_menu`, to samo co w Plikach): pulpit — „Nowy folder” (ikona pod kursorem albo najbliżej),
  „Ułóż ikony”, „Tapeta i wygląd…”; ikona, plik, Kosz, aplikacja na pasku i w menu Start — ich działania, przypinanie i „Zamknij
  okno” (`ZAMKNIJ_OKNO`: ekran prosi aplikację).

## Paski i menu Start
- **Dolny pasek:** Start, przypięte w kolejności właściciela (przeciąganie zmienia), za kreską działające spoza paska. Kropka —
  uruchomiona, kreska w kolorze akcentu — aktywna. Kliknięcie uruchamia, pokazuje albo minimalizuje.
- **Górny pasek:** znak K1, nazwa aktywnej aplikacji, ikony stanu, data i godzina. Ikony to jedna tabela `elementy`, a ich okienka —
  tabela `okienka`; otwarte jest najwyżej jedno, na wspólnej powierzchni, i zamyka je kliknięcie obok albo Super.
- **Menu Start:** 7 wierszy od końca listy (na niskim ekranie mniej), przewijane; „Zablokuj” (tylko z hasłem — `SESJA`), „Uśpij”
  (gdy komputer umie spać — `SEN_STAN`), „Uruchom ponownie”, „Wyłącz”. Menu pokazuje się dopiero po pierwszej klatce nowej treści.
- **Alt+Tab** (`przelacznik.c`): kafelek każdego okna, od ostatnio używanego; puszczenie Alt pokazuje wybrane (`AKTYWUJ_OKNO`), Esc
  zamyka bez zmiany.

### Okienka górnego paska
| Okienko | Co pokazuje | Skąd |
|---|---|---|
| Sieć | stan, nazwa sieci Wi-Fi albo rodzaj, sygnał albo czas połączenia, „Ustawienia sieci”; adresu nie pokazuje | `SIEC_STAN`, `SIEC_NAZWA` |
| Bluetooth (tylko z kartą) | przełącznik radia, zapamiętane urządzenia z baterią; kliknięcie łączy albo rozłącza; „Ustawienia Bluetooth” (parowanie jest tam) | `BT_STAN`, `BT_URZADZENIE`, `BT_NAZWA` |
| Bateria (tylko na laptopie) | procent, stan, czas do pustej albo pełnej, pobór mocy, „Ustawienia baterii” | `BATERIA`, `BATERIA_POMIAR`; otwarte (`BATERIA_OKIENKO`) — odczyt co 2 s |
| Jasność (gdy ekran ma podświetlenie) | suwak 5–100 % | `K1_UST_JASNOSC` od ekranu i do niego (ADR 0092) |
| Dźwięk | wyjście, „Wycisz”, głośność, „Odtwórz próbę”, Korektor, Kons Spatial Audio, „Grają teraz” | usługa dźwięku |
| Mikrofon (tylko gdy ktoś słucha) | źródło, kto słucha, „Wycisz mikrofon” | usługa dźwięku |
| Powiadomienia (dzwonek; znika, gdy są wyłączone) | lista niezamkniętych, od najnowszego; „Wyczyść”, „Nie przeszkadzać”; kropka na dzwonku, gdy jest coś nowego | `powiadomienia.c`, `K1_UST_POWIADOMIENIA` |

- „Ustawienia…”, „Korektor” i „Kons Spatial Audio” to `POKAZ_USTAWIENIA` z miejscem z `K1_UST_MIEJSCA`.
- **Dźwięk:** gui jest klientem sterującym usługi (`k1_dzwiek_klient`, kanał `DZWIEK_KANAL`) i **pamięta jej ustawienia** w skarbcu
  (`K1_OB_GLOSNOSC`, rekord „K1G5”, 82 B: głośność, korektor, sceny i mikrofon obu wyjść; starsze rekordy czyta). Zapis 2 s po zmianie;
  każda nowa usługa dźwięku dostaje wszystko od nowa.
- **Klawisze** głośności i wyciszenia mikrofonu ekran daje tylko powłoce; pigułkę na ekranie pokazuje `GLOSNOSC_POKAZ`.
- **Sesje, które grają albo słuchają** (`DZWIEK_SESJA`), idą do ekranu w `STREFA_DZWIEK` (znak na pasku okna); kliknięcie znaku wraca
  jako `STREFA_WYCISZ`. Otwarty ekran zabezpieczeń wstrzymuje mikrofon dla wszystkich (`WSTRZYMAJ`).

## Powiadomienia (ADR 0128)
Źródła są dwa: K1 (nowa wersja czeka — `AKT_STAN`, `AKT_OPIS`) i programy stref ze zgodą (`POWIADOMIENIE`, dziś sesje Przeglądarki).
- **Pigułka** (`pigulki.c`) stoi w prawym górnym rogu pod paskiem: ikona, kropka sesji, tytuł. Pod kursorem rozwija się w **kartę**: skąd i kiedy,
  tytuł, dwa wiersze treści, ×; przy nowej wersji K1 także „Później” i „Zainstaluj”. Znika po 8 s, a po zejściu kursora po 4 s. Naraz są
  najwyżej trzy, najnowsza najniżej. Póki kursor stoi na którejś, nic się nie przesuwa ani nie znika.
- **Kliknięcie** otwiera to, o czym mowa: okno sesji na wierzch i `POWIADOMIENIE_ODP` dla strony albo Ustawienia → Aktualizacje.
- **Dzwonek** (`dzwonek.c`) trzyma wszystkie niezamknięte: najwyżej 24, z jednej strefy 12. Gdy brakuje miejsca, wypada najstarsze tej strefy.
- **Co wolno pokazać**: `K1_UST_POWIADOMIENIA` (wyłączone, „Nie przeszkadzać”, bez nowej wersji) i `K1_UST_POWIAD_STREFY` (które sesje). Sesje Bank i
  Prywatna zaczynają od wyłączonych (`K1_STREFY_POWIAD_OD_RAZU`).
- **Tylko pod dzwonkiem** — bez pigułki — zostaje to, co przyszło przy „Nie przeszkadzać”, przy pełnym ekranie sesji i pod ekranem hasła.
- **Treść** jest wyłącznie w pamięci gui. W logu i opisie ekranu są numery („Powiadomienie 1”, „Na liście 2”). Koniec sesji, która zapomina,
  zabiera jej powiadomienia; po innej zostają na liście, ale strona już o kliknięciu nie usłyszy.

## Sesje przeglądarki i aplikacje ze Sklepu
- **Przeglądarka** to jedna pozycja na pasku, pulpicie i w menu Start (`POZYCJA_MENU_STREFY`), a każde okno sesji — osobna na pasku
  (`POZYCJA_STREFY`, kropka w kolorze sesji). Otwarcie pyta „Którą sesję otworzyć?” (`sesje.c`): kafelek na każdą strefę z tym samym
  obrazem, ze stanem „pamięta”, „zapomina”, „otwarta” albo „zamyka się…”. Nowa sesja to nowy wiersz `K1_STREFY`, gui się nie zmienia.
- **Aplikacja ze Sklepu** ma jedno okno (`jedno_okno`), więc wygląda jak aplikacja K1: jeden element paska, bez okienka sesji. Stan
  i ikony — `sklep.c`; ikona to znak producenta w kole koloru strefy (`k1_ikona_w_kole`).
- **Fokus:** zmiana aktywnego okna → `STREFA_FOKUS` do nadzorcy (rozdzielacz pamięci).
- W logu i opisie ekranu sesja to zawsze „sesja N”: nazwa jest tekstem użytkownika.

## Okienka
Wszystkie rysuje panel menu kontekstowego (`kontekst.c`; okienko innego modułu to `struct okienko_wlasne`):

| Okienko | Przyczyna | Odpowiedź |
|---|---|---|
| „<tytuł> nie może ruszyć” / „zamknęła się” | `STREFA_STAN` z powodem | „Rozumiem” |
| „<tytuł> rysuje procesorem” | `STREFA_PROCESOR`: szybka grafika włączona, a karta, która ją ma, nie rysuje; wraca aż do odpowiedzi. Karta bez szybkiej grafiki (np. X230) — bez okienka, mówią o niej Ustawienia → Przeglądarka | „Rozumiem” |
| „Mało pamięci” | `MALO_PAMIECI` i `STREFA_PRZYDZIAL` | „Zamknij” przy sesji albo „Później” |
| „<sesja> pobrała plik” | `POBRANIE`, gdy K1 ma zapytać (niżej) | `POBRANIE_DECYZJA`: „Zapisz w Pobranych”, „Zapisz i otwórz w…”, „Zostaw w przeglądarce” albo „Zostaw w programie”. Kliknięcie obok nie zamyka |
| „<sesja> · nie zapisano pliku” | `POBRANIE_WYNIK` z błędem | „OK”; okienko mówi, dlaczego |
| „Nowa wersja K1 nie uruchomiła się” | `AB_NIEUDANA` | „Pokaż w Ustawieniach” (`OTWORZ_AKTUALIZACJE`) albo „Rozumiem” |
| „Ta wersja K1 jest za stara”, „Dane na dysku są starsze niż ostatnio” | `OCHRONA` (TPM, ADR 0057) | „Pokaż w Ustawieniach”; „To moje dane” |
| „Podłączono nową klawiaturę / mysz / kartę sieciową”, „Podłączono słuchawki albo mikrofon” | `OCHRONA` a = `K1_OCHR_USB` (ADR 0060, 0120, 0138) | „Pozwól” / „Nie pozwalaj” |
| „To urządzenie nie zagra w K1”, „Ten mikrofon nie nagra w K1” | `DZWIEK_USB` b = 1: karta z USB nie przyjmuje dźwięku K1 (`dzwiek.md`) | „Rozumiem”; okienko tylko mówi, dźwięk zostaje tam, gdzie był |
| „Ustaw hasło” | `SESJA` b = 1 przy pierwszym starcie | formularz na ekranie zabezpieczeń albo „Później” |

Okienka ochrony to jedna tabela w `ochrona.c` (tytuł, tekst, przyciski, akcje).

## Pliki ze stref (ADR 0104)
Nadzorca mówi o pliku ze strefy (`POBRANIE`, e = `K1_POB_ROD_*`), a pulpit nie pyta, gdy zgodą był już gest użytkownika:
- **zmieniona wersja pliku z Plików** (Ctrl+S): zapisuje ją od razu nadzorca; pulpit tylko mówi o tym przyciskiem na pasku okna;
- **pobrany plik** idzie prosto do Pobranych, gdy użytkownik kliknął albo nacisnął klawisz w oknie tej strefy w ostatnich 10 minutach
  (`STREFA_GEST` do ekranu). Bez gestu, w sesji, która zapomina, i przy wyłączonym przełączniku — okienko z pytaniem.

**Krótka wiadomość** (`wiadomosc.c`): po zapisie bez okienka — na dole po prawej przez 8 s nazwa pliku, „Otwórz w…” i „Pokaż”. Kolejne
pliki w tym czasie liczy, nie układa jednej na drugiej.

**Panel „Pliki w tym oknie”** (`pliki_okna.c`) otwiera przycisk „Pliki” na pasku okna strefy: najpierw pliki, które są tylko w programie
(„Zapisz w Plikach”), potem zapisane, z miejscem i godziną — kliknięcie pokazuje plik w Plikach. Na dole „Otwórz plik z Plików…”,
a w programie, który plików nie otwiera (Discord), „Dodaj plik z Plików…”: okno „Wybór pliku” (`DOK_WYBIERZ` c = strefa) i kopia do
strefy, w drugim przypadku jakby upuszczona na środek okna (`STREFA_UPUSC`). Lista żyje tak długo jak okno. W logu tylko numery.

**Program z plikiem na wierzchu:** gdy użytkownik otwiera plik w programie, który ma już okno, nadzorca mówi o tym (`STREFA_POKAZ`),
a pulpit wyciąga to okno na wierzch, także zminimalizowane.

**Okno plików dla programu strefy** (`pliki_prosba.c`, ADR 0105): „Otwórz” i „Zapisz jako” programu (`OKNO_PLIKOW`) otwierają okno
„Wybór pliku” K1. Tylko gdy użytkownik kliknął albo nacisnął klawisz w oknie tej strefy w ostatnich 30 s i po zamknięciu
poprzedniego takiego okna, i gdy żadne inne okno wyboru nie jest otwarte. Inaczej odmowa (`OKNO_PLIKOW_ODP`) i program pokazuje swoje.

**„Otwórz w…”** to menu programów dla typu pliku, z tej samej tabeli co menu Plików (`k1_menu_za_pomoca`).

## Gesty trzema palcami (ADR 0115)
Ekran przysyła `GEST`, a `gesty.c` robi resztę zwykłymi prośbami o okna:

| Gest | Skutek |
|---|---|
| w górę | wszystkie okna jako kafelki (panel z Alt+Tab, `przelacznik.c`); zostaje, aż któryś się wybierze. Klik obok albo drugi gest zamyka |
| w dół | wszystkie okna na pasek; jeszcze raz — wracają te same, w tej samej kolejności |
| w lewo, w prawo | poprzednie i następne okno w kolejności otwierania, w kółko; schowane na pasku są pomijane |

## Ekran zabezpieczeń (ADR 0061)
Ctrl+Alt+Del rozpoznaje ekran i daje go tylko powłoce. gui pokazuje powierzchnię `K1_POW_ZABEZPIECZENIA`, którą ekran trzyma nad
wszystkim i przyciemnia resztę; aplikacja tego skrótu nie dostaje. Wiersze: „Zablokuj” i „Wyloguj” (tylko z hasłem), „Hasło”, „Uśpij”
(gdy komputer umie spać), „Uruchom ponownie”, „Wyłącz”. Formularz hasła (`haslo.c`) — ustaw, zmień, wyłącz — jest tylko tutaj: hasło idzie w zapieczętowanym memfd prosto do
skarbca (`SKARB_HASLO` przyjmuje tylko od gui), jest od razu czyszczone i nigdy nie trafia do logu.

## Skala interfejsu (ADR 0089)
Pulpit liczy i rysuje w **pikselach interfejsu**, jak aplikacje. Nowa skala albo rozdzielczość przychodzi jako `WITAJ` od nowa: `uloz()`
zamyka menu i okienka i tworzy panele od nowa. Stare usuwa **przed** utworzeniem nowych, bo razem przekraczały budżet pamięci
powierzchni w ekranie. Ikony, które nie mieszczą się w mniejszej siatce, trafiają na najbliższe wolne komórki (`rozm_dopasuj`).

## Opis ekranu dla testów (ADR 0045)
Panele to „Powitanie”, „Pasek”, „Pasek górny”, „Menu Start”, „Pulpit”, „Menu”, „Okienko”, „Okienko paska”, „Przełącznik okien”, „Pliki w oknie”, „Wiadomość”. Elementy mają nazwy K1, pliki
i sesje — „plik N”, „sesja N”. Zegar, liczby i wersja to miejsca zmienne. Położenia w logu („pulpit gotowy: …”, „menu Start otwarte
…”, „ikony na pulpicie …”) są w pikselach interfejsu; w skali testy klikają po nazwach.

## Granica zaufania
Klient ekranu w roli **powłoki**. Nie widzi treści okien, nie ma plików ani urządzeń. Każdy komunikat sprawdza
(`k1_komunikat_sprawdz`), a od nadzorcy przyjmuje tylko z UID 0.

## Uprawnienia
UID/GID 102: seccomp — baza, `memfd_create`, `ftruncate`; Landlock bez ścieżek; 128 MiB, 1 proces; `RLIMIT_FSIZE` 72 MiB (warstwa pulpitu na
cały ekran do 4096 × 2160 w dwóch połowach).

## Wejścia i wyjścia

| fd | Z kim | Co |
|---|---|---|
| 3 | ekran | `WITAJ`, ustawienia (także język i motyw), `KLAWISZE_PULPITU`, wskaźnik, klawisze (`KLAWISZ`: Super, Alt+Tab, Ctrl+Alt+Del, głośność), `PRZEWIN`, `GEST` (tylko powłoka), lista okien (`OKNO`); powierzchnie w memfd |
| 4 | do nadzorcy | `URUCHOM` (Pliki: z miejscem; Instalator: b = 1 w miejscu ekranu powitalnego), `URUCHOM_STREFE`, `WYLACZ` (0 wyłącz, 1 uruchom ponownie, 2 zablokuj, 3 uśpij), `KOMPUTER` (ekran powitalny pokazuje komputer), `BATERIA_OKIENKO`, `POKAZ_USTAWIENIA`, `STREFA_FOKUS`, `POWITANIE_DYSK`, odpowiedzi okienek |
| 5 | od nadzorcy, jednokierunkowo | `POWITANIE` (zawsze pierwszy: nośnik, z którego K1 wystartował, czy dane na nim zostają i czy na dysku jest już K1), stan (bateria, sieć, sesje, Sklep, aktualizacje, ochrona, `SEN_STAN`: czy komputer umie spać i jak skończył się ostatni sen), `KOMPUTER` z `ZASOBY_KARTY` i `ZASOBY_SPRZET`, `POKAZ_APL` (okno na wierzch), `DZWIEK_KANAL`, `STREFY_STAN`, `STREFA_NAZWA` |
| 6 | skarbiec | rozmieszczenie (`K1_OB_ROZMIESZCZENIE`, rekord „K1R3”: pasek i ikony; starsze czyta), głośność, folder Pulpit (`DOK_SPIS`, `DOK_OTWORZ`, `DOK_PRZENIES`, `DOK_KOSZ`, `DOK_OPROZNIJ`), plik dla programu strefy (`DOK_WYBIERZ`, `DOK_DO_STREFY`), hasło |

Rozmieszczenie jest czytane przy starcie (≤ 1,5 s; błąd — domyślne) i zapisywane po każdej zmianie. Bez skarbca działa do końca gui.
Wpis aplikacji albo strefy, której ta K1 nie ma (zapisała go nowsza K1, np. Beta przed powrotem do Głównej), jest pomijany,
a reszta paska i pulpitu zostaje. Najbliższy zapis już go nie zawiera, więc po powrocie do nowszej K1 taką aplikację przypina się
na nowo. Każdy inny błąd w zapisie, także w pomijanym wpisie, daje rozmieszczenie domyślne.

## Obsługa błędów
Zamknięty kanał do ekranu → koniec, nadzorca uruchomi ponownie. Po awarii okna aplikacji zostają, a nowa powłoka dostaje ich listę.

## Powierzchnia ataku
Komunikaty 32 B od ekranu, nadzorcy, skarbca i usługi dźwięku; tekst powiadomienia ze strefy (`k1_powiad_czytaj`, `fuzz_powiad`); rozmieszczenie i lista plików ze skarbca (parsery z fuzzingiem). Przejęta
powłoka może przestawiać, minimalizować i prosić o zamknięcie okien, uruchamiać aplikacje, wyłączyć komputer, poznać nazwy plików z
folderu Pulpit, przenieść je do Kosza albo folderu Pulpitu i opróżnić Kosz. Nie czyta treści ani innych folderów (RYZYKA R27, R48).

## Testy
| Test | Co |
|---|---|
| `test-m4.sh` | menu Start, paski, okienka, uruchamianie, minimalizacja, Alt+Tab, przypinanie i przeciąganie ikon, rozmieszczenie po ponownym starcie, Kosz i pliki na pulpicie, ekran zabezpieczeń i hasło |
| `test-powitanie.sh`, `podglad_powitania` | ekran powitalny: kroki, klawiatura, Instalator w miejscu karty, drugi start bez niego (negatywny) |
| `test-jezyk.sh` | pulpit i okna po angielsku, zmiana języka przy otwartych oknach, żadnego polskiego tekstu (negatywny) |
| `test-powiadomienia.sh` | pigułki, karta, dzwonek, „Nie przeszkadzać”, przełączniki; zła treść i zalew ze strefy (negatywny) |
| `test_powiad_lista`, `test_powiad`, `fuzz_powiad` | kolejność, limity i czas na liście; tekst dobry i zły |
| `test-m5.sh` | okienko baterii z liczbami z tablicy ACPI, zgoda na urządzenie USB, „Ustaw hasło” |
| `test-dzwiek.sh`, `test-jasnosc.sh`, `test-siec.sh`, `test-wifi.sh` | okienka górnego paska |
| `test-strefa.sh`, `test-sklep.sh`, `test-pliki.sh` | okienka stref, aplikacja ze Sklepu na pasku, przeciąganie plików |
| `test-wzorce.sh`, `test-skala.sh` | wygląd co do piksela, pulpit w innych skalach |
| w systemie | klatka, zabronione działania (negatywny), awaria gui — okna zostają, cudza warstwa pulpitu odrzucona |
| `test_rozmieszczenie`, `fuzz_rozmieszczenie` | reguły pulpitu, uszkodzony zapis, wpisy aplikacji z innej K1 |
| `test_dokumenty` | pulpit przenosi tylko pliki Pulpitu (negatywny) |
