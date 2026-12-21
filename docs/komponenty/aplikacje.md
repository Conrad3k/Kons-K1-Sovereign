# Komponent: aplikacje natywne (`/rdzen/aplikacje/<program>`)

| | |
|---|---|
| **Status** | PRZETESTOWANE (0.4, Zasoby i Ekran: 0.5.0) — `scripts/test-m4.sh`, testy w systemie (klatki, próby) |
| **Kod** | `src/aplikacje/*/main.c`, szkielet `src/przybornik/k1_aplikacja.c` |
| **Decyzje** | ADR 0008; do 0.13 (Bezpieczny start, ADR 0053) aplikacje leżą w obrazie rdzenia (`/rdzen/aplikacje`), potem podpisane obrazy w `/aplikacje` |

**Opis ekranu dla testów (0.10.2 krok 2, ADR 0045).** Każde okno aplikacji ma w obrazie testowym tabelę elementów
(`src/przybornik/k1_opis_klient.c`): `k1_aplikacja` nazywa okno jego tytułem, a przybornik sam zgłasza to, co rysuje —
przyciski `k1_przycisk`, wiersze `k1_menu`, segmenty `k1_segment`, „Minimalizuj” i „Zamknij” ramki. Własne elementy
(sekcje Ustawień, kafelki, listy) aplikacja zgłasza `k1_el(rodzaj, nazwa, x, y, w, h, stan)` tam, gdzie je rysuje — tylko
z nazwą K1 (etykieta, tytuł), nigdy z tekstem użytkownika, nazwą pliku ani sesji. Bez klienta testowego nic się nie dzieje.
**Miejsca zmienne (0.10.2 krok 3):** to, co w oknie zmienia się samo, aplikacja zgłasza `k1_el(K1_EL_ZMIENNE, …)` —
zrzuty wzorcowe (`docs/TESTY.md`) tego nie porównują. Dziś: Ustawienia — zegar (Data i czas), numer wersji
(Informacje), bateria, miejsce na pliki, karty sieciowe (`zmienne()` w `ustawienia.h`); Zasoby — liczby, wykresy, sesje,
usługi i czas pracy. Nowa liczba albo czas w oknie, które ma zrzut wzorcowy = nowe miejsce zmienne.

**Skala interfejsu (0.21.0 krok 3, ADR 0089).** Aplikacja liczy, rysuje i dostaje zdarzenia w **pikselach interfejsu**
(`apl.szer`, `apl.wys`, punkty `WSKAZNIK`, `PRZEWIN`, `UPUSZCZANIE`, rozmiar ekranu z `WITAJ`); przybornik (`k1_klient.c`)
przelicza je na piksele ekranu dla ekranu — powierzchnia, zatwierdzony prostokąt, położenie panelu, elementy opisu ekranu.
Skalę obowiązującą ekran daje tuż przed `WITAJ`; gdy się zmieni, `k1_aplikacja` wymienia okno (`k1_pow_zamien`, log „okno
w skali N % (S×W px)”) i rysuje je od nowa. Obraz w pamięci okna (`k1_obraz`) jest w pikselach ekranu —
`k1_obraz_szer`/`k1_obraz_wys` dają jego rozmiar w pikselach interfejsu.
Zdjęcia i obrazy liczone piksel po pikselu są w **pikselach ekranu** (krok 4) — ostre w każdej skali: widok zdjęcia
w Podglądzie (dopasowany do obszaru okna w pikselach ekranu; „najwyżej 100 %” to piksel zdjęcia na piksel ekranu),
miniatura w szczegółach Plików (dekoder daje ją w rozmiarze pola w pikselach ekranu), miniatury tapet w Ustawieniach →
Wygląd (rysowane od nowa w rozmiarze karty, gdy zmieni się skala); wycinki okna (`k1_wycinek`) w Instalatorze, Ustawieniach
→ Miejsce i liście Muzyki. Położenia w logach aplikacji („układ: …”, „przycisk tapety”) są w pikselach interfejsu
względem okna — testy w skali klikają po nazwach (`scripts/test-skala.sh`).

## Cel
Każda aplikacja to jeden wiersz w `K1_APLIKACJE` (`src/wspolne/k1_uslugi.h`) i katalog
`src/aplikacje/<program>/`; każda ma tu swój rozdział (sprawdza `scripts/sprawdz-czytelnosc.py`).

**Przewijanie (0.10.0 krok 4).** Kółko myszy i dwa palce na touchpadzie przesuwają to, co jest **pod kursorem**,
także w oknie bez fokusu (komunikat `PRZEWIN` od ekranu → `k1_apl.przewin`; `k1_przewin_wiersze`: ząbek = 3 wiersze,
części ząbka z touchpada się sumują). Gdzie: lista w **Plikach** (log „lista przewinięta: od wiersza N z M”, najwyżej
2 razy na sekundę — testy przewijają według niego), lista notatek i sam tekst w **Notatkach** (kursor zostaje, gdzie
był — klawisz albo kliknięcie wraca do niego), lista w **Wyborze pliku**, powiększone zdjęcie w **Podglądzie** (ząbek =
60 px; dopasowane do okna — bez zmian). Ustawienia, Zasoby, Zegar, Kalkulator i Instalator mieszczą się w oknie — nie
przewijają (lista sieci Wi-Fi pokazuje najwyżej 6 — przewijanie jej to pomysł na później).

### Zegar
Tarcza analogowa (sekundnik w kolorze akcentu), godzina, data po polsku, czas
letni/zimowy.
**Drugi zegar (0.20.5, `drugi.c`):** pod tarczą karta z godziną w wybranym mieście, jego odstępem od UTC, różnicą
względem Polski i „dziś / jutro / wczoraj”; miasto zmieniają strzałki na karcie („Poprzednie miasto”, „Następne miasto”),
← → i kółko nad kartą (dookoła listy). Miasta to wiersze `K1_MIASTA` (`src/wspolne/k1_czas.h`: klucz, nazwa, odstęp
w minutach, reguła czasu letniego UE / USA / Australia / Nowa Zelandia; K1 nie ma bazy stref czasowych — nowe miasto =
wiersz, z regułą z tej czwórki albo bez czasu letniego). Wybór pamięta skarbiec: obiekt `K1_OB_MIASTO` (klucz miasta)
przez kanał `KANAL_SKARBCA` (fd 4), zapis 0,8 s po ostatniej zmianie i przy zamknięciu okna; brak skarbca — miasto
domyślne (Londyn), okno działa dalej. Log: „drugi zegar: <klucz> (ze skarbca | domyślne miasto | zapisano)” — klucz
to tekst K1, nie użytkownika. Karta jest miejscem zmiennym w opisie ekranu („drugi zegar”).

### Notatki
Od 0.5.8 wiele notatek: z lewej lista (tytuł = pierwsza niepusta linia, pod nim druga; ostatnio zmieniona na
górze, strzałki przewijania gdy się nie mieszczą), „Nowa notatka” (Ctrl+N), obok przycisk z folderem —
**„Otwórz…”** (Ctrl+O, 0.8.0): okno wyboru pliku K1, Ctrl+↑/↓ — poprzednia/następna, „Usuń notatkę” w stopce
z potwierdzeniem. Pisanie z polskimi znakami (AltGr), strzałki, Home/End, Backspace, Delete, Enter, kliknięcie
ustawia kursor, zawijanie wierszy, zapis automatyczny (0,8 s po zmianie; napis w stopce mówi, gdzie zapisano).
**Schowek (0.11.0 krok 5, `schowek.c`):** Shift ze strzałkami, Home i End zaznacza, od 0.21.5 (#23) także
przeciągnięcie myszą z wciśniętym lewym przyciskiem (poza tekst — przewija) i Shift+klik, Ctrl+A — całość; Ctrl+C kopiuje
zaznaczenie, Ctrl+X wycina, Ctrl+V wkleja (zastępuje zaznaczenie; „\r\n” → nowy wiersz; co się nie mieści w notatce,
zostaje poza nią). Tekst trzyma ekran; wkleić można też tekst z przeglądarki (i odwrotnie). Ctrl+V działa też w polach
tekstowych: nazwa pliku w Plikach, hasło sieci Wi-Fi i nazwa sesji w Ustawieniach (`k1_pole_wklej` — tabulatory i nowe
wiersze jako spacje); hasła K1 i pola z hasłami nie da się skopiować.

**Od 0.8.0 każda notatka to plik** (ADR 0030) w **Dokumenty › Notatki** (do 256 najnowszych notatek po 16 KB — przy
większej liczbie komunikat „Pokazano 256 najnowszych notatek”, starsze są w Plikach; 0.8.1): nazwa pliku
idzie za pierwszym wierszem („Lista: zakupy?” → „Lista zakupy”; bez znaków, których nazwa nie może mieć), dopóki
użytkownik nie zmieni jej w Plikach; ta sama nazwa w folderze — „ (2)”. Nowa notatka staje się plikiem przy
pierwszym zapisie; pusta znika po przejściu do innej (plik — do Kosza). „Usuń notatkę” przenosi plik do Kosza
(przywrócisz go w Plikach). Plik tekstowy otwarty w Notatkach z Plików, z pulpitu („Otwórz za pomocą”) albo przez
„Otwórz…” dochodzi do listy; zamiast „Usuń notatkę” ma „Zamknij plik” (plik zostaje na swoim miejscu); większy
niż 16 KB — komunikat w stopce. (Przeniesienie notatek z 0.5.6–0.7.6 do plików, które 0.8.0–0.8.7 robiły przy
pierwszym uruchomieniu, usunięto w 0.9.0 — decyzja właściciela z 2026-11-12: takie notatki nie przejdą już do Plików.)
**Notatki nie gubią tekstu** (0.8.1): notatka, której treści skarbiec nie oddał, jest tylko do odczytu („Nie udało
się wczytać tej notatki — spróbuję ponownie.”) — klawisz nie zapisze pustej notatki na plik; Notatki próbują znowu
przy następnej zmianie plików. Gdy plik notatki trafi do Kosza (w Plikach), a w notatce jest niezapisany tekst,
Notatki zapisują go jako nowy plik w Dokumenty › Notatki („Plik tej notatki trafił do Kosza — zapisano jej kopię.”);
notatka bez nowego tekstu po prostu znika z listy (jej plik jest w Koszu). Folder Notatek skarbiec pamięta po
numerze — zmiana jego nazwy, przeniesienie albo plik o nazwie „Notatki” nie tworzą „Notatki (2)”.
Moduły: `main.c` (okno), `spis.c` (lista, nazwy), `pliki.c` (skarbiec, nadzorca), `tekst.c`, `schowek.c` (zaznaczanie, kopiowanie i wklejanie).

### Wybór pliku
(0.8.0, ADR 0030, `src/aplikacje/wybor/`, UID 207) — **okno wyboru pliku K1**: gdy aplikacja prosi o plik
(`DOK_WYBIERZ`), skarbiec prosi nadzorcę o to okno i mówi mu, kto prosi i o jaki typ albo rodzinę typów
(`DOK_PROSBA`; rodzina od 0.8.2 — Podgląd prosi o „obrazy”, ADR 0037). Na górze
„Notatki prosi o plik (Dokument tekstowy). Dostanie tylko ten, który wybierzesz.”; z lewej stałe foldery, nad
listą „w górę” i ścieżka; lista: foldery, potem pliki (innego typu — wyszarzone); „Anuluj” i „Otwórz”
(też podwójne kliknięcie i Enter; Esc i × = „Anuluj”). Okno widzi tylko nazwy widocznych plików (bez treści,
bez Kosza); wybór idzie do skarbca (`DOK_WYBRANO`), który daje aplikacji dostęp do tego jednego pliku. Nie ma
go w menu Start ani na pulpicie (kolumna -1 w `K1_APLIKACJE`); otwarte ręcznie bez prośby — „Żadna aplikacja
nie prosi teraz o plik.” Moduły: `main.c` (okno), `dane.c` (skarbiec).

### Ustawienia
Wygląd (motyw jasny/ciemny, tapeta: 5 wariantów z miniaturami, po 4 w rzędzie; od 0.8.0 szósty kafelek „Zdjęcie”, gdy
ekran ma zdjęcie ustawione w Plikach — bez niego podpowiedź, jak je ustawić; samego zdjęcia Ustawienia nie widzą), Ekran
(trzy listy rozwijane — `k1_lista`, `ekran.c`: „Rozdzielczość” z trybów od ekranu, do 18, „zalecana” =
preferowana przez monitor/kartę, zmiana w locie, ADR 0012; „Odświeżanie” — „Największe (N Hz)” (domyślnie) i każde, które
karta podaje przy tej rozdzielczości; „Skala” — „Automatycznie (N %)” i 75–150 %, kroki za duże dla
ekranu wyszarzone, ADR 0089; od 0.23.0 blok „Jasność” — słońce, suwak 5–100 % i procent, `USTAW` `K1_UST_JASNOSC` przy
przeciąganiu, log „jasność: N% (suwak)” po puszczeniu; ekran bez podświetlenia — „Ten ekran nie ma podświetlenia, którym
K1 może sterować”, ADR 0092), Bateria (0.5.5, `bateria.c`: procent, stan, wykres naładowania od uruchomienia — linia
w kolorze akcentu z delikatnym wypełnieniem, pasek pod wykresem = zasilacz podłączony, godzina startu,
najniższy poziom; od 0.6.0 pod wykresem ostatnie wcześniejsze uruchomienie z małym wykresem — archiwum
od nadzorcy jako zapieczętowany memfd `BATERIA_ARCH`; to zakładka „Stan”, obok „Zasilanie” — niżej; od 0.11.8 krok 3 `USTAWIENIA_MIEJSCE` (Bateria; do 0.12.3 krok 3: `BATERIA_POKAZ`) od nadzorcy —
przycisk „Ustawienia baterii” w okienku baterii na górnym pasku — pokazuje tę sekcję), Hasło (0.5.7: włącz / zmień / wyłącz, pola z kropkami, Tab/Enter/Esc;
przez skarbiec — fd 5; od 0.13.0 krok 6, ADR 0061: tylko stan „Hasło przy włączaniu: włączone / wyłączone” i podpowiedź
„naciśnij Ctrl+Alt+Del i wybierz „Hasło”” — formularz jest na ekranie zabezpieczeń, okno nigdy nie prosi o hasło K1), Mysz (prędkość),
Data i czas (sekundy na pasku), Aplikacje (0.8.0, `aplikacje.c`; od 0.8.2 krok 5 — **każdy** typ pliku i jego
domyślna aplikacja: „Dokument tekstowy — Notatki”, „Obrazy (PNG, JPEG, GIF, BMP, WebP) — Podgląd” (typy jednej rodziny
w jednym wierszu), „Plik”, „Dokument PDF”, „Archiwum ZIP” — „K1 nie ma jeszcze aplikacji do tego typu pliku”; typ, który
otwierają co najmniej dwie aplikacje, ma przyciski wyboru (dziś żaden), wybór ustawia całą rodzinę; Pliki nie są już
aplikacją do otwierania — pokazują każdy plik; ustawienie ekranu `K1_UST_OTWIERANIE` + typ, zapisane w skarbcu; dopisek
odsyła do „Otwórz za pomocą”; od 0.14.0 krok 2b, gdy jest zainstalowana aplikacja ze Sklepu — zakładki „Ze Sklepu |
Otwieranie plików”, w pierwszej karta każdej aplikacji ze Sklepu: miejsce, zgody, „Pamięta | Zapomina”, „Szybka grafika
i filmy”, od 0.14.0 krok 4 „Mikrofon” (tylko aplikacja ze zgodą na mikrofon — Discord; włączony po instalacji, D5; karta
z opisem w dwóch wierszach: „Zajmuje ok. … MB.”, „Ma dostęp do: …”), „Usuń…” z „Usuń też dane aplikacji” —
`aplikacje_sklep.c`, `docs/komponenty/sklep.md`), Miejsce (0.8.5 krok 3, `miejsce.c`; decyzje właściciela D1–D3, szkic B w `docs/WYGLAD.md`): miejsce na pliki
w K1-DANE (nie pamięć RAM — ta jest w Zasobach; bez K1-DANE: „Pliki są tylko w pamięci do wyłączenia komputera”):
„Wolne: X z Y”, szeroki pasek podzielony na części w kolorach (największy folder — akcent, Kosz i „System” — szare,
mała część co najmniej 3 px), pod nim legenda w dwóch kolumnach (kolor, nazwa, rozmiar jak w Plikach) — foldery stałe,
Kosz, od 0.10.0 krok 5 „Strefy” (dyski sesji przeglądarki, które pamiętają; szałwia `#5F8A6A`), „System” (reszta
zajętego: ustawienia, notatki systemu, stare wersje); części puste nie są pokazane; suma części = zajęte. Pod legendą „Zapas systemu: X — zawsze wolny, żeby dało się zapisać zmiany.” (rezerwa skarbca) i „Pliki i foldery:
n z 16 384”. Liczby od skarbca: `SKARB_INFO` → `SKARB_MIEJSCE`, `SKARB_PODZIAL` → `SKARB_CZESC` (tylko liczby);
przy wejściu do sekcji i co 3 s, gdy jest pokazana (import w Plikach widać od razu). Na pendrivie K1 z wolnym miejscem za
K1-DANE: „Pendrive ma jeszcze X nieużywanego miejsca.” i przycisk **„Użyj całego pendrive'a na dane”** (przeniesiony
z Informacji) — kliknięcie = zgoda, `SKARB_POWIEKSZ`, w trakcie „Powiększam… Nie wyjmuj pendrive'a.”, potem „Gotowe.
Cały pendrive jest teraz na dane.” (ADR 0033, `komponenty/skarbiec.md`). Sieć (0.9.0 krok 7, `siec.c`; decyzja D1:
szkic B w `docs/WYGLAD.md`): kafelek na każdą kartę sieciową komputera (nazwa z tabeli `K1_KARTY_SIECIOWE` albo rodzaj
i identyfikator, linijka opisu, plakietka stanu: Połączono / Łączę… / Brak kabla / Uruchamiam… / Nie odpowiada / Brak sterownika /
Nieobsługiwana), pod nimi „Szczegóły karty przewodowej” (sterownik z jądra, łącze: prędkość i dupleks, adres karty
(MAC), adres w sieci z maską i routerem — gdy połączono); log „sieć: Intel 82574L: Połączono; szczegóły: e1000e, łącze
(kafelki od x,y co 76)” (bez adresu). Od 0.9.1 (krok 1, D1: szkic A; `wifi.c`) pod tytułem zakładki „Wi-Fi | Karty
sieciowe” (log „sieć: zakładki od x,y”): Wi-Fi — przełącznik radia (`WIFI_WLACZ`) i lista sieci w pobliżu (wachlarz z siłą
sygnału, nazwa, kłódka, uwaga; najwyżej 6 wierszy), przy pokazaniu prośba o szukanie (`WIFI_SZUKAJ`); log „wifi: włączone;
sieci 5 (z hasłem 4, otwarte 1, inne 0); wiersze od x,y co 40; przełącznik x,y; rodzaje 2,1,3,4,3; połączenie s (rząd r)” — bez
nazw sieci. Od 0.9.1 krok 2 (`wifi_haslo.c`, D1, D2, D4): kliknięcie sieci rozwija jej wiersz — pole hasła (kropki, nigdy
hasło), „Połącz” (sieć otwarta: napis „Sieć niezabezpieczona…”; zapamiętana: „Połącz” i „Zapomnij tę sieć”; połączona:
„Zapomnij tę sieć”); przy wierszu „Połączono”, „Łączę…” albo „zapamiętana”; złe hasło: czerwona ramka pola i „Złe hasło.
Spróbuj jeszcze raz.” pod nim; Esc zamyka wiersz, wyjście z sekcji czyści wpisane hasło. Hasło idzie raz prosto do usługi
siec (fd 6, `KANAL_DO_SIECI`: `WIFI_HASLO`, `WIFI_WYBRANA`, `WIFI_POLACZ`, `WIFI_ZAPOMNIJ`) — nie przez nadzorcę; stan wraca
w `WIFI_POLACZENIE`. Log „wifi: rząd i otwarty (rodzaj r); pole x,y; Połącz x,y; Zapomnij x,y”. Karty sieciowe — kafelki
jak wyżej, karta Wi-Fi z plakietką Włączone/Wyłączone. Przeglądarka (0.10.0 krok 5, `przegladarka.c`; ADR 0020 p. 2, D2; od 0.10.9 krok 2 do kroku 5 pod listą sesji cicha linia
o filmach kartą (`FILMY_KARTA` — od kroku 6 tylko w logu: filmy kartą nie w 0.10.9, `filmy.md`; od 0.13.2 krok 4 znowu, pod linią
o szybkiej grafice: „Karta graficzna rozpakowuje filmy: H.264.” / na komputerze bez szybkiej grafiki „Bez szybkiej grafiki
filmy rozpakowuje procesor.” / „Ten komputer nie rozpakowuje filmów kartą graficzną.” / „Sprawdzam…”); od kroku 5
pod listą linia — `POSR_KARTA`: „Karta graficzna tego komputera obsługuje szybką grafikę.” / „Ten komputer nie obsługuje
szybkiej grafiki: karta nie oddziela pracy stref.” / „Ten komputer nie obsługuje szybkiej grafiki.” / „Pośrednik grafiki
nie uruchomił się (kod N)…”, `posrednik.md`;
sekcja przed Informacjami — testy klikają sekcje po numerach; od 0.10.1 krok 4 wygląd wg D5 właściciela — szkic A „karta
na sesję”): karta na każdą sesję przeglądarki (od nadzorcy: `STREFA_NAZWA`, `STREFY_STAN`; `pole`, zaokrąglenie 10, jak
karty w Sieci) — kropka w kolorze sesji, nazwa, pod nią jedno zdanie stanu („Pamięta zalogowania, zakładki i historię.” /
„Zapomina wszystko po zamknięciu.” / „Otwarta teraz — zmiana zadziała od następnego otwarcia.”), w dolnym rzędzie ciche
„Zmień nazwę” (pole tekstu w miejscu nazwy, Enter albo „Zapisz”, Esc albo „Anuluj”; nazwa sprawdzana jak u nadzorcy —
`k1_strefa_nazwa_dobra`, do 20 bajtów; `STREFA_NAZWA`) i „Wyczyść dane…” (pytanie w okienku przybornika „Wyczyścić dane
sesji <nazwa>?” — „Wyczyść dane” wysyła `STREFA_WYCZYSC`, „Anuluj”, Esc albo kliknięcie obok zamyka; nieczynne, gdy sesja
jest otwarta; wynik `STREFA_WYCZYSZCZONO` jako napis pod listą), po prawej przełącznik „Pamięta | Zapomina”
(`STREFA_TRWALOSC`); od 0.10.9 krok 6 (D5, D9 „A”) w prawym górnym rogu karty przełącznik „Szybka grafika” (od 0.13.2 krok 4,
D1 „A”: „Szybka grafika i filmy” — obejmuje też filmy kartą)
(`STREFY_GRAFIKA` od nadzorcy, `STREFA_GRAFIKA` do niego; od następnego otwarcia sesji; domyślnie włączony tylko w Ogólnej;
wyciszony, gdy karta komputera nie obsługuje szybkiej grafiki — dlaczego, mówi linia pod listą; w opisie ekranu przycisk
„Szybka grafika N”, N = numer strefy; w logu przy każdej karcie „grafika 0|1”). Od 0.13.5 krok 2 (ADR 0065, D1: A) pod
nim przełącznik **„Mikrofon”** — strony tej sesji mogą słyszeć mikrofon (Firefox i tak pyta); domyślnie wyłączony w każdej
sesji, od następnego otwarcia (`STREFA_GRAFIKA` b = `K1_PRZEL_MIKROFON` do nadzorcy, `STREFY_GRAFIKA` c od niego; opis
ekranu „Mikrofon N”, w logu „mikrofon 0|1”); karta sesji ma przez niego 108 px (było 88). Uwagi tylko, gdy dotyczą — jedna spokojna linia nad listą: bez K1-DANE „K1 działa bez dysku danych —
każda sesja zapomni po zamknięciu.” (przełącznik wyciszony na „Zapomina”, bez „Wyczyść dane…”), bez wirtualizacji
„Wirtualizacja wyłączona — sesje nie ruszą. Włącz ją w BIOS-ie.”. Jeden układ (`uklad()`) dla rysowania, kliknięć i logu.
Log „przeglądarka: sesje 3 (dane na dysku 1, wirtualizacja 1): 2 pamięta, karta x,y wxh, grafika 1; …”
(od 0.10.9 krok 6 bez położeń przycisków — ma je opis ekranu) i „przeglądarka: pytanie o sesję N: Wyczyść dane x,y; Anuluj x,y” — numery stref, nigdy nazwy (tekst
użytkownika). Aktualizacje przez sieć (0.10.5 krok 2, `aktualizacje_siec.c`, `aktualizacje_galaz.c`, ADR 0046 — `docs/komponenty/aktualizacja.md`): na dysku z K1 zamiast zdania o pendrivie — „Sprawdzono o 14:05. Masz najnowszą wersję.” (czas polski z `k1_czas_warszawa`; do 0.10.7 `localtime_r` z musl otwierał `/etc/localtime` i klatka kończyła Ustawienia kodem 159 — krok 5) / „Pobieram K1 X… 45 %” / „K1 X jest gotowa do instalacji.” z opisem każdej nowszej wersji (D13) i „Zainstaluj i uruchom ponownie”; „Sprawdź teraz”; „Wróć do poprzedniej wersji (X)” z pytaniem (D7); od 0.22.0 krok 5 (ADR 0090) pod kreską lista rozwijana „Gałąź aktualizacji” („Główna” / „zalecana”, „Beta” / „nowości wcześniej, mogą mieć błędy”) — wybór Bety pyta okienkiem „Przełączyć na gałąź Beta?” („Anuluj” / „Przełącz na Betę”, Esc zamyka), powrót na Główną bez pytania (na budowie Beta pod polem zdanie D3 „Zostajesz przy X BETA…”); u dołu przełącznik „Sprawdzaj sam” (D4); wersje z gałęzi Beta mają dopisek „BETA”. Od 0.13.0 (ADR 0056): „K1 X jest pobrana. Za kilka minut będzie gotowa.” z wyjaśnieniem, gdy pobrana wersja czeka 20 minut (zwłoka wydania, D1: A; od 0.14.6 z przyciskiem „Zainstaluj teraz”), i „Nie mogę sprawdzić, czy masz najnowszą wersję.” — „Informacja o wydaniach jest starsza niż 7 dni. K1 spróbuje ponownie później.” (z „Sprawdź teraz”). Na pendrivie przy nowszej wersji w wydaniu: „Jest nowsza wersja K1 X. Nagraj nowy pendrive z wydania na GitHubie.” (D5). Od 0.13.0 krok 2 (ADR 0057): `OCHRONA` od nadzorcy (fd 7) — w podpisie kafelka wersji „· chroni TPM” / „· bez TPM” / „· TPM 1.2 nieużywany” / „· TPM niedostępny”; starsza wersja niż generacja w TPM — wiersz pod kafelkiem „Ta wersja K1 jest za stara dla tego komputera: dane są zamknięte do aktualizacji.” Aktualizacje (0.10.5 krok 1, `aktualizacje.c`; decyzja właściciela D1: szkic A „kafel wersji”, ikona B —
strzałka w kółku skierowana w dół (uwaga właściciela); sekcja przed Informacjami): u góry kafel z samym numerem wersji, która działa (np. „0.10.5”, w budowie Beta „0.22.3 BETA” —
uwaga właściciela 2026-11-17: bez „Kons K1”), i pod nim „Zweryfikowano” (manifest działającego miejsca podpisany kluczem K1;
bez podpisu „wersja deweloperska”) · skąd działa: „działa z miejsca A/B na dysku”, „działa z pendrive'a”, „działa bez
instalacji”. Pod kafelkiem jedno zdanie stanu i jeden przycisk: K1 z dysku — „Aktualizacja: z pendrive'a z nowszą wersją K1.”
i co jest w drugim miejscu; nieudana próba — „Nowa wersja X nie uruchomiła się — działa poprzednia.” (terakota) i
„Rozumiem”; czekająca nowa wersja — „wystartuje na próbę przy następnym uruchomieniu”; pendrive K1 z nowszą wersją niż
dysk — „Na dysku tego komputera jest starsza wersja: X.” i **„Zaktualizuj K1 na dysku do Y”** (przeniesione z Instalatora,
D3; dane zostają, bez wpisywania), w trakcie „Aktualizuję K1 na dysku… <etap>” z paskiem postępu, potem „Gotowe. Y czeka na
dysku obok X.” i „Uruchom ponownie”; ta sama wersja na dysku — „Zapisz K1 na dysku jeszcze raz” (zwykły przycisk: wersja
deweloperska ma za każdym razem ten sam numer — tak pozwalał Instalator); nowsza wersja na dysku, dysk bez K1, dwa pendrive'y K1 — zdanie bez
przycisku; błąd — tekst z `k1_inst_teksty.h` i „Sprawdź jeszcze raz”. Kanał od nadzorcy fd 7 (`KANAL_AKTUALIZACJI`: te same
`INST_*` co Instalator, ale nadzorca przyjmuje od Ustawień tylko aktualizację — `inst_prawa.c`); `USTAWIENIA_MIEJSCE` (Aktualizacje; do 0.12.3 krok 3: `AKT_POKAZ`) pokazuje sekcję
(link Instalatora, okienko pulpitu po nieudanej próbie). Log „aktualizacje: <stan> (dysk: X, pendrive: Y); przycisk x,y”
(stany: sprawdzam, bez instalacji, na dysku, nieudana próba, dysk starszy, ta sama wersja, dysk nowszy, dysk bez K1, dwa
pendrive'y, trwa, gotowe, błąd). Aktualizacja przez sieć — w kroku 2 tej wersji. Okno Ustawień od 0.10.5 krok 1 ma
720 × 520 (D2: dwanaście sekcji; wcześniej 680 × 480; od 0.12.0 krok 2 trzynaście — mieszczą się). Dźwięk (0.12.0 krok 2,
`dzwiek.c`; sekcja przed Informacjami): „Wyjście” — „Głośniki” albo „Słuchawki” (samo: karta mówi, co jest w gnieździe
słuchawek; podpowiedź „Słuchawki przejmują dźwięk same po podłączeniu.”), okrągły przycisk „Wycisz”, suwak „Głośność”
z procentami (ten sam `k1_suwak` co w okienku „Dźwięk” i pigułce), „Odtwórz próbę” (do 0.13.5 pod nią dopisek „K1 pamięta
głośność głośników i słuchawek osobno.” — jego miejsce wziął mikrofon); bez karty — jedno zdanie. **Mikrofon** (0.13.5
krok 1, `mikrofon.c`, ADR 0065, D3: A) — pod kreską na zakładce „Głośność”: „Mikrofon” i źródło („Wbudowany” / „W
słuchawkach”, podpowiedź „Mikrofon słuchawek przejmuje nagrywanie sam.”; karta bez wejścia — „Ta karta dźwiękowa nie ma
mikrofonu.”), okrągły przycisk „Wycisz mikrofon”, suwak „Poziom mikrofonu” z procentami, przycisk „Powiedz coś” i pasek
poziomu: póki włączony („Zatrzymaj”), usługa daje Ustawieniom sam poziom (`DZWIEK_MIKROFON` POZIOM) i pasek rośnie
w kolorze akcentu; kończy się drugim kliknięciem, inną zakładką albo sekcją i z Ustawieniami. Log: „mikrofon: słucham
poziomu”, raz „mikrofon: słychać (poziom ponad połowę)”, przy końcu „mikrofon: próba zakończona, najgłośniej N%” —
nigdy poziomy w czasie. Opis ekranu: „Wycisz mikrofon”, „Poziom mikrofonu”, „Powiedz coś” / „Zatrzymaj”, „Pasek poziomu”
(miejsce zmienne). Ustawienia są klientem sterującym usługi dźwięku jak gui
(wspólny `k1_dzwiek_klient` w przyborniku): kanał od nadzorcy na fd 4 (`DZWIEK_KANAL`, od nowa po restarcie usługi albo
Ustawień), stan, głośność wyjścia, które gra, próba we własnym pierścieniu. Głośność zapamiętuje gui (słyszy każdą zmianę).
Od 0.12.3 krok 2 Dźwięk ma pod tytułem zakładki „Głośność | Korektor” (jak Sieć). **Korektor** (`korektor.c`, D2: A — szkic
z 2026-11-26): przełącznik „Głośniki | Słuchawki” (na start wyjście, które gra; obok „Gra teraz: …”), „Zeruj”, gotowe
ustawienia jako kafelki (Płaski, Więcej basu, Wyraźny głos, Laptop, Słuchawki, Muzyka, Film; wybrane — w akcencie; inne
położenie suwaków — dodatkowy kafelek „Własne”), skala +12 / 0 dB / −12 i dziesięć pionowych suwaków (31 Hz … 16 kHz,
krok 0,5 dB; nad każdym wartość, pod nim pasmo). Każda zmiana idzie od razu do usługi (`DZWIEK_KOREKTOR`); log
„korektor (Głośniki): Więcej basu”. Opis ekranu: kafelki po nazwach ustawień, suwaki „Pasmo 31” … „Pasmo 16k”.
`USTAWIENIA_MIEJSCE` od nadzorcy (fd 4; a = KOREKTOR — wiersz „Korektor” okienka „Dźwięk” na górnym pasku) otwiera Dźwięk
na zakładce Korektor. Od 0.12.3 krok 3 trzecia zakładka **Kons Spatial Audio** (`przestrzen.c`; D3: A, D5, D7: A; zakładki
450 × 32). Od kroku 4 (D4: A — widok z góry, D6: A — jedna „Własna”; `przestrzen.c` + rysunek sceny `scena.c`): u góry
przełącznik „Głośniki | Słuchawki” (na start wyjście, które gra) i przełącznik „Kons Spatial Audio” z dopiskiem „dźwięk
przestrzenny”; z lewej **scena** z góry — głowa w środku, pasma jako kolorowe łuki szerokości z punktem (przeciąganie punktu:
kierunek i odległość, końców łuku: szerokość), bas jako pierścień wokół głowy (tylko odległość), na głośnikach tył
przygaszony („na głośnikach tył gra z przodu”); pod nią wybrane pasmo słowami („Środek 500 Hz – 4 kHz”, „przód · szerokość
60° · odległość 20 %”). Z prawej kafelki scen (Naturalny, Kino, Koncert, Pokój, Głos, Własna — wybrana w akcencie, przy
wyłączonym tylko obwódka; „Własna” blada, póki jej nie ma), lista „Pasma” (kropka, nazwa, kierunek; kliknięcie wybiera
pasmo) i „Posłuchaj” (szum po kolei w każdym paśmie przez scenę; pasmo, które gra, jest pogrubione i ma poświatę na scenie;
dla wyjścia, które nie gra — „Podłącz słuchawki” / „Odłącz słuchawki”, nieaktywny). Klawiatura: Tab — następne pasmo,
strzałki — kierunek i odległość, + / − — szerokość. Kliknięcie sceny ją włącza; przesunięcie pasma też, i robi z niej
„Własną” (koniec ruchu idzie do usługi także jako „Własna” wyjścia — `k1_dzwk_scena_wlasna`; gotowa scena jej nie kasuje,
kafelek ją przywraca). Każda zmiana idzie od razu do usługi (`DZWIEK_SCENA`); log „scena (Słuchawki): Kino”, „posłuchaj:
pasmo Góra”. Opis ekranu: przełącznik „Kons Spatial Audio” (przycisk; wybrany — włączony), kafelki po nazwach scen
(wybrany — ta gra), punkty pasm po nazwach pasm („Bas” — pierścień, „Środek”…), wiersze listy „pasmo Bas”…, „Posłuchaj”.
`USTAWIENIA_MIEJSCE` a = PRZESTRZEN (wiersz „Kons Spatial Audio” okienka „Dźwięk”) otwiera tę zakładkę.
Informacje (`informacje.c`): wersja, ekran, jądro, gdzie są dane, od 0.15.0 wiersz „Strefy” („Przeglądarka i aplikacje ze
Sklepu: osobne maszyny” — decyzja właściciela: ta informacja jest w Ustawieniach i dokumentacji, nie na oknach); od 0.13.0 krok 4 (ADR 0059, D4: A) przycisk „Zapisz raport
na pendrive” — ten sam raport co w trybie ratunkowym (wersja, nośniki, dyski, ostatnie wpisy logu; bez plików i haseł)
na pierwszy pendrive bez K1 (FAT32/FAT16): `INST_START` obiekt = 0, a = `K1_INST_RAPORT` kanałem aktualizacji (fd 7),
wynik `INST_WYNIK` b = `K1_INST_RAPORT` (`aktualizacje.c` przekazuje go `informacje_wynik`); pod przyciskiem stan słowami
z `k1_raport_opis` (przybornik — te same zdania co ekran ratunkowy), log „informacje: raport zapisany / niezapisany (kod
N)”. Wydanie nie pisze nic na port szeregowy: raport to sposób na zgłoszenie błędu. Wygląd (karty tapet) — od 0.13.0
krok 4 w `wyglad.c` (podział przed rozbudową); Ekran — od 0.21.0 krok 8 w `ekran.c`: lista otwarta dostaje pierwsza
wskaźnik, kółko i Esc (`main.c`: `lista_ekranu`, `przewin`), wybór idzie do ekranu jako `USTAW` (`K1_UST_ROZDZIELCZOSC`,
`K1_UST_ODSWIEZANIE`, `K1_UST_SKALA`; ekran zapisuje wszystkie), log „skala: wybrana …, automatyczna … %, obowiązuje … %”,
„odświeżanie: wybrane … (0 = największe), do wyboru: …” i raz „tryby ekranu: …” — wiersze list w opisie ekranu (`k1_el`
`K1_EL_POLE` „Rozdzielczość”, „Odświeżanie”, „Skala”, wiersze `K1_EL_WIERSZ` po tekście, np. „1024 × 768”, „60 Hz”, „125 %”; test: `q.wybierz_z_listy`).
Od 0.10.7 krok 1 sekcje mają sam tytuł, bez opisu pod nim (zasada właściciela Z2, `docs/WYGLAD.md`); treść zaczyna się
32 px pod tytułem (`seg_y()` w `ustawienia.h`), w Sieci w tym miejscu stoją zakładki, a jej treść pod nimi (`SIEC_Y`).
**Bateria → Zasilanie** (`bateria_zasilanie.c`, ADR 0096): lista „Plan zasilania” (Automatyczny, Oszczędzanie energii,
Zrównoważony, Wysoka wydajność; pod nią, co plan w mocy robi na tym komputerze), przy dwóch kartach graficznych lista „Druga
karta graficzna” (Śpi, gdy nie jest potrzebna / Zawsze gotowa) i karty graficzne: nazwa i co karta teraz robi (`karta_opis_stanu`
w `zasoby/modele.c`, te same słowa co w Zasobach). Bez baterii sekcja nazywa się „Zasilanie” (`sekcja_nazwa()` w `main.c`)
i ma samą tę treść. Log „zasilanie: plan P, w mocy M, usypianie drugiej karty U, kart N, możliwości F”; po wyborze
„zasilanie: <lista> → N”.
Wnętrza sekcji (`docs/WYGLAD.md`, „Ustawienia: sekcje w środku”; numery `S_*` stałe, log „sekcje na liście: …” dla testów): Ekran — do 0.20 tryby w rzędach
po 3 (od 0.21.0 listy rozwijane, wyżej), karty tapet w opisie ekranu; Informacje — wizytówka, wersja jądra
z `jadro/wersja.env` (`K1_JADRO`, Makefile); Hasło — karta ze stanem i wyjaśnieniem, pod nią podpowiedź „Ctrl+Alt+Del → Hasło” (0.13.0 krok 6); Aplikacje — wiersze.

### Instalator
(0.5.9, ADR 0018, `src/aplikacje/instalacja/`, UID 204) — lista dysków od nadzorcy,
instalacja po wpisaniu „USUŃ”, postęp, „Wyłącz komputer”, Secure Boot. Od 0.10.5 (krok 1, D3) bez aktualizacji: przy
dysku z K1 karta „Aktualizacja jest teraz w Ustawieniach.” z linkiem „Otwórz Ustawienia → Aktualizacje”
(`OTWORZ_AKTUALIZACJE`; log „aktualizacja jest w Ustawieniach; link x,y”); opis w menu Start „Instalacja na dysku, Secure
Boot”. Bez dostępu do dysków — szczegóły: `komponenty/instalator.md`. Od 0.14.4 (krok 1 planu 0.14.8, ADR 0072, D2 „B”) przy każdym
dysku **mapa**: cienki pasek partycji i legenda (Windows, Odzyskiwanie Windows, Linux, Kons K1, wolne miejsce… z rozmiarem
i BitLockerem — tylko rodzaje i rozmiary od nadzorcy, nigdy nazwa z dysku), a „Na pewno?” wylicza, co zniknie; „Anuluj”
jest głównym przyciskiem, „Usuń wszystko i zainstaluj” zwykłym (Enter go nie naciska). Moduły: `main.c` (kanał, klawisze,
mysz), `uklad.c` (stan, karty, przyciski), `ekrany.c`, `mapa_dysku.c` (grupy rodzajów — jedna tabela). Logi dla testów:
„mapa dysku N: stan …, części … [rodzaj:MiB…]; środek x,y”, „potwierdzenie: dysk N; usuń i zainstaluj x,y, anuluj x,y (cel C)”.
Od 0.14.8 krok 2 (ADR 0076, D1 „A”, D3 „A”) na dysku z innym systemem ekran **„Gdzie zainstalować K1?”** (opcje jedna pod
drugą: „Obok innych systemów” — wolne miejsce od 16 GB, mniej → wyszarzone z „Zrób więcej w Windowsie: Zarządzanie dyskami
→ Zmniejsz wolumin.”; na dysku z K1 obok innego systemu „Od nowa w miejscu K1” i „Usuń K1 z tego dysku”; zawsze „Cały
dysk”) i **„K1 obok innych systemów”** (co się stanie, ostrzeżenie o kluczu odzyskiwania BitLockera, przełącznik
„Uruchamiaj K1 domyślnie”, wyłączony); „Usuń K1” — potwierdzenie z „USUŃ”, postęp „Usuwam K1”. Od 0.16.0 (ADR 0081)
trzecia opcja „W partycji przygotowanej dla K1” (partycja NTFS/FAT zrobiona w Windowsie dla K1) → „Na pewno?” z „USUŃ”
i przyciskiem „Usuń partycję i zainstaluj”; przy za małym wolnym miejscu podpowiedź „Zmniejsz wolumin (zostaw je
nieprzydzielone)”. Moduł `obok.c` (opcje,
oba ekrany). Logi: „gdzie: dysk N, miejsce M (od X MiB, Y MiB, BitLocker B), opcji K; opcja 1 x,y co h; dalej x,y, wróć
x,y”, „gdzie: wybrano J (cel C)”, „obok: dysk N; przełącznik x,y; zainstaluj x,y, wróć x,y”, „potwierdzono: …”,
„usunięto K1 z dysku”.

### Kalkulator
(0.7.1, `src/aplikacje/kalkulator/`, UID 205) — cztery działania liczone od lewej do
prawej (jak w zwykłym kalkulatorze: 12 + 7 × 3 = 57), procent (200 + 10 % = 220), zmiana znaku, pamięć
(MC, MR, M+, M−), C / CE / cofnij; liczby po polsku (przecinek, odstęp co trzy cyfry, do 15 cyfr, potem
zapis „1,5e20”); dzielenie przez zero — „Nie można dzielić przez zero”. Klawiatura: cyfry, + − * /,
Enter albo =, Backspace, Esc, % i klawiatura numeryczna. Silnik bez rysowania (`liczydlo.c`, test na
hoście `test_kalkulator`), okno w `main.c`. Bez dostępu do plików i sieci, bez kanałów od nadzorcy.

### Zasoby
(0.5.0, ADR 0012) — procesor (procent wszystkich rdzeni) i pamięć (użyta z całości)
całego systemu: liczba + wykres z ostatniej minuty (jedna seria, kolor akcentu, linia 2 px);
tabela działających usług i aplikacji: procesor i pamięć każdej (z ich cgroup; od 0.8.2 najwyżej 14 wierszy,
ostatni „… i jeszcze n” — okno mieści się na ekranie 1024 × 768); czas pracy systemu. Dane od
nadzorcy co sekundę (fd 4), sprawdzane: nadawca UID 0, bez deskryptorów, każde pole.
0.6.3: wiersz **Bateria** (`BATERIA_POMIAR`, do 0.11.8 `ZASOBY_BATERIA`): procent, pobór mocy w W (`power_now` albo prąd ×
napięcie, uśredniony przez nadzorcę: połowa każdego nowego odczytu — od 0.8.7, wcześniej 30 %; liczba dogania
zmianę w ok. 15 s, resztę opóźnienia daje sama bateria, która też uśrednia; od nowa przy zmianie ładowanie ↔
rozładowanie; odczyt co 2 s, gdy Zasoby działają) i czas do rozładowania / naładowania (energia ÷
pobór; brak szacunku poniżej 0,1 W i powyżej 99 h).
0.10.1 krok 3 (D3 właściciela: szkic B „paski sesji”): nad usługami część **„Sesje przeglądarki”** (gdy działa strefa bez
sesji, np. strefa próbna w testach — „Strefy”): przy każdej działającej sesji kropka w jej kolorze, nazwa (od nadzorcy:
`STREFA_NAZWA` — tekst użytkownika, nigdy w logu), „1,1 GB z 2,8 GB” i pasek 10 px — ile używa (kolor sesji) z tego, ile
może dostać (`STREFA_PRZYDZIAL`: górna granica minus to, co K1 trzyma w jej balonie); bez zdania pod nimi (0.10.7 krok 1). Usług jest wtedy o tyle mniej wierszy, ile zajmują sesje (najmniej 3). Log raz na
strefę: „strefa N: używa X MiB z Y MiB”. Zapis pamięci („850 MB”, „1,2 GB”) — `k1_pamiec_tekst` przybornika (to samo
w okienku „Mało pamięci”).
0.10.10 krok 2 (decyzja właściciela z 2026-11-20: zakładki z wykresami, pobór mocy karty i całego laptopa): u góry
przełącznik dwóch **zakładek** — „Procesor i pamięć” (wszystko wyżej; usług najwyżej 12 wierszy, okno tej samej wysokości)
i „Karta graficzna” (`karta.c`, z `ZASOBY_KARTA`): **obciążenie karty** — liczba i wykres z ostatniej minuty (część czasu,
w której karta nie spała: i915 RC6, RC6p i RC6pp), **taktowanie** („650 z 1050 MHz”), **pobór mocy** — wykres dwóch linii: karta
(kolor akcentu, licznik RAPL „uncore”) i cały laptop (szara, z baterii — tylko gdy laptop działa na baterii), skala od
5 W w górę (od 0.14.8 krok 3, ADR 0077: karta ekranu — przy dwóch kartach ta z ekranem laptopa; od 0.15.5, ADR 0080:
karta szybkiej grafiki — ta, którą rysują strefy, bez niej karta ekranu; karta AMD — obciążenie
z czasu, przez który karta pracowała nad prośbami K1 (liczniki jądra na każdy otwarty plik karty pośredników grafiki:
najbardziej zajęta część karty — 3D, filmy, kopiowanie — w czasie od poprzedniego pomiaru), taktowanie z `pp_dpm_sclk`, pobór mocy karty nieznany — procesory AMD nie mają RAPL „uncore”); **sesje rysujące kartą** (kropka w kolorze sesji i jej nazwa — te, którym działa pośrednik grafiki) albo
„Żadna sesja nie rysuje teraz kartą.”. Od 0.25.5 (właściciel: „wciąż nie wiadomo, czy ta akceleracja działa”) zamiast nich
**„Czym rysują sesje”** (`STREFA_KARTA`): wiersz na każdą otwartą sesję z szybką grafiką — kropka, nazwa i to, co mówi jej
ostatni pomiar: „kartą · w 10 s N zgłoszeń pracy karty[, filmy: M]”, „procesorem · w 10 s 0 zgłoszeń karty, N obrazów
okna”, „procesorem: karta nie dała szybkiej grafiki przy starcie”, „procesorem: pośrednik grafiki się zakończył” albo „nic
teraz: okno się nie zmienia”; bez takich sesji — „Żadna sesja z szybką grafiką nie jest otwarta.”. Okno, które stoi, daje
niskie obciążenie, choć sesja rysuje kartą — liczby zgłoszeń mówią prawdę. Bez karty i915 ani amdgpu (QEMU, inna karta) albo bez RAPL: „Ta karta graficzna nie podaje
swojego obciążenia” / „Pobór mocy nieznany…”. Log: „zakładki: x,y i x,y” (raz), „zakładka: …” przy przełączeniu,
„karta: obciążenie …‰, taktowanie … z … MHz, moc karty … mW…” (raz).
0.24.0 (życzenie właściciela z 2026-12-18): zamiast dwóch zakładek — z lewej kolumna **plakietek Zasobów**: Procesor,
Pamięć, Sieć, Karta graficzna i Bateria (tylko gdy jest bateria); na plakietce procent (procesor, pamięć, wykorzystanie
łącza, obciążenie karty, naładowanie; „–”, gdy nieznany) i pod nim wiersz więcej (rdzenie, „3,2 GB z 7,6 GB”, łącze,
taktowanie, stan baterii) — na każdej plakietce (życzenie właściciela z 2026-12-20; na niewybranej bledszy). Wybrana ma
z prawej swój **panel**: Procesor — wykres i usługi; Pamięć — wykres, sesje i usługi; Sieć
(`siec.c`, z `ZASOBY_SIEC`) — wykres pobierania (kolor akcentu) i wysyłania (szara linia) z ostatniej minuty, skala 1, 2 albo
5 × 10ⁿ od 64 KB/s, łącze („Kabel, 1000 Mb/s”, „Wi-Fi, 866 Mb/s”, „Brak połączenia”) i wykorzystanie łącza (kierunek bardziej
obciążony wobec prędkości łącza; nieznane, gdy łącze nie podaje prędkości) — cały ruch K1, także sesji; Karta graficzna —
jak wyżej; Bateria — pasek naładowania, stan, pobór mocy, czas. Czas pracy systemu pod plakietkami. Plakietki to jedna tabela
(`K1_PLAKIETKI`, `plakietki.c`); wykresy wspólne (`wykres.c`), procesor, pamięć i bateria w `system.c`. Okno 788 × 500.
0.24.1 (życzenie właściciela z 2026-12-19, „jak w menedżerze zadań Windowsa”): panel zaczyna się wierszem tytułu — nazwa
plakietki i z prawej **model urządzenia** (`urzadzenia.c`): procesor — nazwa z CPUID (instrukcja procesora, bez pliku;
„(R)”, „(TM)” i podwójne spacje usunięte), pamięć — ile jej jest, karta graficzna i karta sieciowa — nazwa z tabeli
`K1_MODELE` (`modele.c`, czyste, `test_modele`; nazwy z bazy pci.ids dla kart, które znamy — X230, IdeaPad, Zephyrus,
QEMU), inaczej producent z `K1_PRODUCENCI` i numer urządzenia albo „Urządzenie 8086:1234”; karta USB — „Karta USB …”.
Numery kart daje nadzorca (`ZASOBY_SPRZET`), nazwy nigdy nie wychodzą z okna. Nagłówki wewnątrz paneli: „Wykorzystanie”,
„W użyciu”, „Ruch”, „Obciążenie”, „Naładowanie”. Usług najwyżej 10 wierszy (okno tej samej wysokości). Log raz przy zmianie:
„urządzenia: karta 8086:0166, sieć 8086:1502 (0)” — same numery.
0.24.2 (życzenie właściciela z 2026-12-19: „pokazywane są oba GPU, jeśli są dwa, a nazwy zgodne z prawdą — jak te sprzęty
przedstawiają się jądru; jeśli się nie da, ogólniej”): każda karta graficzna z urządzeniem PCI ma swoją plakietkę — przy
jednej „Karta graficzna” jak dotąd, przy dwóch „Karta graficzna 1” (ta, którą rysują sesje: obciążenie, taktowanie, pobór
mocy, sesje) i „Karta graficzna 2” (obciążenie i taktowanie; śpiąca: na plakietce „Śpi”, zamiast wykresu „Karta śpi: nic nie
rysuje i prawie nie bierze prądu”; „Czy śpi” mówi, co karta robi i dlaczego; „Sesje K1 nie rysują tą kartą.”); trzeciej karty Zasoby nie pokazują (`K1_ZASOBY_KARTY_MAKS`).
Karta mówi jądru tylko liczby — producenta, urządzenie i rewizję PCI; nazwa, pod którą jest sprzedawana, pochodzi z tabel
każdego Linuksa (`src/zewnetrzne/karty/`, bez zmian): karty AMD z `amdgpu.ids` biblioteki libdrm — po urządzeniu **i
rewizji** (1002:1681 rew. c8 to Radeon 680M, rew. c9 — 660M; dawna tabela pokazywała „660M / 680M”), karty Intela
z `pci_ids` Mesy (iris, crocus); karta spoza nich — ogólna nazwa producenta („AMD Radeon”, „Intel Graphics”, „NVIDIA”);
QEMU i virtio — `K1_MODELE`. Tabela `K1_MODELE` ma już tylko karty sieciowe (i QEMU). Log raz przy zmianie: „karta 0 z 2:
1002:1681 rew. c8 — AMD Radeon 680M” (urządzenie, nie sekret), „urządzenia: sieć 14c3:0616 (2)”; „karta 0: obciążenie …”
(raz na kartę).
Log: „plakietka: <nazwa>” przy wyborze, „sieć: pobieranie … KiB/s, wysyłanie … KiB/s, łącze … Mb/s (kabel)” (raz);
plakietki są w opisie ekranu jako zakładki (`q.klik_w("Zasoby", "Sieć", "zakladka")`).

### Pliki
(0.8.0, ADR 0029, `src/aplikacje/pliki/`, UID 206) — pliki i foldery użytkownika, jak w Windows: z lewej
stałe foldery (Pulpit, Dokumenty, Obrazy, Muzyka, Wideo, Pobrane) i Kosz (pełny — z kulką papieru); nad listą
„w górę” i ścieżka („Dokumenty › Projekt”); przyciski miejsca: „Nowy folder” (od razu zmiana nazwy, jak
w Windows), a po zaznaczeniu także „Otwórz”, „Zmień nazwę”, „Usuń” (do Kosza); w Koszu: „Opróżnij Kosz”, a po
zaznaczeniu „Przywróć”, „Usuń na zawsze” (oba usuwające z pytaniem w stopce). Od 0.10.7 (krok 3, D4) przyciski, które
wymagają zaznaczenia, i szczegóły z prawej pokazują się dopiero przy zaznaczeniu (tabela `PRZYCISKI` w `przyciski.c`);
pusty folder ma na środku szary znak „Warstwy”, „Ten folder jest pusty” i przycisk „Nowy folder” (log „przyciski: …;
w środku: Nowy folder x,y”). Opis ekranu: miejsca z lewej (zakładki „Dokumenty”, „Kosz”…), wiersze listy („wiersz N”,
nigdy nazwa), daty jako miejsca zmienne. Przywrócony plik, którego folder jest w Koszu (albo już nie istnieje), trafia do
Dokumentów — stopka to mówi („Folder „Projekt” jest w Koszu — przywrócono do Dokumentów.”, 0.8.1). Gdy zostało mniej
niż 10 % miejsca na pliki, stopka mówi „Mało miejsca na pliki: zostało X z Y” (`SKARB_MIEJSCE` po każdej liście, 0.8.1). Lista: najpierw foldery, potem pliki po nazwie; kolumny nazwa, data zmiany
(w Koszu: usunięcia), rozmiar; podwójne kliknięcie (Enter, przycisk „Otwórz”) otwiera folder, a plik — w domyślnej
aplikacji jego typu (Ustawienia → Aplikacje; tekst — Notatki, zdjęcie — od 0.8.2 **Podgląd**); typ bez aplikacji (PDF,
ZIP, „Plik”) — stopka „K1 nie ma jeszcze aplikacji do tego typu pliku.” (0.8.2 krok 5: nigdy cisza). **Menu pod prawym
przyciskiem** (0.8.2 krok 5, `menu.c`; to samo co na pulpicie — `k1_menu` w przyborniku): plik — „Otwórz”, „Otwórz za
pomocą ›” (obok rozwija się lista aplikacji, które otwierają ten typ — `K1_OTWIERANIE`, ta, która otwiera go teraz,
z ✓; przy co najmniej dwóch także „Zawsze otwieraj tą aplikacją”), „Zmień nazwę”, „Usuń”; folder — „Otwórz”, „Zmień
nazwę”, „Usuń”; w Koszu — „Przywróć”, „Usuń na zawsze”; na pendrivie — „Importuj” (folder: „Otwórz”). Typ bez aplikacji:
„Otwórz” wyszarzone, pod nim powód (do 0.11.0 krok 3 także „Otwórz za pomocą” — teraz są w nim sesje przeglądarki). Wybrana aplikacja dostaje ten jeden plik (`DOK_OTWORZ`, ADR
0030). Do 0.8.1 był przycisk „Otwórz w…”, który podmieniał rząd przycisków. Z prawej **szczegóły** zaznaczonego (do 0.8.2 „podgląd” — decyzja D1): ikona,
nazwa, typ (rozpoznany z zawartości), rozmiar, daty, pochodzenie („utworzony w K1”, „z pendrive'a”, od 0.11.0 krok 2 —
ADR 0052, D3 „A” — „z przeglądarki · Ogólna”: plik pobrany w sesji przeglądarki i zapisany w Pobranych po „Zapisz
w Pobranych” w okienku K1; tekst z kolumny „skąd” wiersza strefy), w Koszu — za ile dni. Od 0.11.0 krok 3 (ADR 0052, D4
„A”) menu pliku (Pliki i pulpit, `k1_menu`): „Otwórz za pomocą” zawsze czynne — po aplikacjach K1 sesje przeglądarki
(„Przeglądarka · Ogólna”, Bank, Prywatna: kopia otwiera się w nowej karcie), i **„Wyślij do”** z tymi sesjami (kopia trafia
do folderu „Z K1” sesji — do wybrania na stronie); zamkniętą sesję K1 otwiera
zniknie; plik tekstowy — początek treści (do 64 KiB, `DOK_CZYTAJ`); **zdjęcie** (0.8.0 krok 4, ADR 0032; PNG i JPEG,
od 0.8.2 także GIF, BMP, WebP — rodzina „obrazy”) — zmniejszone do 200×150 przez usługę `dekoder`
(`komponenty/dekoder.md`; plik idzie do niego kawałkami prosto od skarbca — **miniatura**; uszkodzone: „Miniatura
niedostępna”, ponad 100 Mpx: „Zdjęcie ma 150 Mpx — / K1 pokazuje do 100 Mpx”, za mało pamięci: „Za mało pamięci na
miniaturę”), a pod nim
przycisk **„Ustaw jako tapetę”** (poza Koszem): zdjęcie do 2560×1600 idzie od dekodera prosto do ekranu, postęp i wynik
w stopce. Klawisze: Enter (otwórz folder),
Backspace (w górę), F2 (zmień nazwę), Delete (do Kosza), strzałki, Esc. Złe nazwy (`\ / : * ? " < > |`,
kropka na końcu) i zajęte — komunikat w stopce. **Pendrive** (0.8.0 krok 3, ADR 0031): gdy włożony jest pendrive
(nie pendrive K1), pod Koszem pojawia się miejsce „Pendrive” — jego foldery i pliki (tylko do odczytu: bez zmiany nazwy
i usuwania) czyta usługa `czytnik` (`komponenty/czytnik.md`); przyciski „Importuj” (zaznaczony plik) i „Importuj
wszystkie” (pliki folderu): zdjęcia (rodzina „obrazy”) do Obrazów, reszta do Dokumentów, pochodzenie „z pendrive'a”; od 0.8.1
(krok 4) pliki do 4 GB, kawałkami po 1 MiB prosto z czytnika do skarbca (Pliki nie czytają treści; przy dużym pliku
stopka: „Importowanie: 1 z 3… 120 z 300 MB”), wyjęty pendrive w trakcie — skarbiec usuwa już zapisane kawałki;
miniatura zdjęcia do 128 MB i 100 Mpx (limity dekodera, od 0.8.2; wcześniej 16 MB i 24 Mpx); postęp i wynik w stopce; wyjęty pendrive — powrót do Dokumentów.
Od 0.8.2 (krok 2): folder z pendrive'a przychodzi w kolejnych listach (po 1024; stopka „Czytanie folderu… n
elementów”), widać i można zaimportować do 16 384 elementów jednego folderu („Importuj wszystkie” — gdy cały folder
jest już wczytany); plik dostaje czas „zmieniono” z pendrive'a (`DOK_CZAS`), a ponowny import pomija plik, który już
jest w Obrazach / Dokumentach z pendrive'a z tą samą nazwą, rozmiarem i czasem — stopka „Pominięto n — już
zaimportowane” (decyzja D3); brak miejsca i limit wpisów przerywają import z powodem: „Brak miejsca na pliki —
zaimportowano n z m.”, „Brak miejsca w pamięci (K1 działa bez nośnika danych) — …”, „Za dużo plików i folderów (K1
mieści 16 384) — …”. Lista sortowana `qsort` (16 384 elementy).
**Zaznaczanie wielu i przeciąganie** (0.8.2 krok 6, L24 faza A, decyzje D6 i D8, szkic z 2026-11-12): Ctrl+klik dokłada
albo odejmuje element, Shift+klik zaznacza od ostatnio klikniętego do tego (Ctrl+Shift — dokłada zakres), Ctrl+A —
wszystko w miejscu (także na pendrivie); zaznaczone wiersze mają kreskę w kolorze akcentu, szczegóły i stopka mówią
„Zaznaczone: n” (`k1_zaznaczenie` w przyborniku). Przyciski „Usuń”, „Przywróć”, „Usuń na zawsze”, „Importuj” i menu
pod prawym przyciskiem na jednym z zaznaczonych („Zaznaczone: n” — `k1_menu_wielu`) działają na wszystkie; „Otwórz”
i „Zmień nazwę” — na jeden. Zaznaczone (albo wiersz, który się chwyciło) **przeciąga się** lewym przyciskiem na folder
na liście albo na miejsce z lewej (stały folder, Kosz, Pendrive): przy kursorze półprzezroczysta karteczka z nazwą
i liczbą, pod nią znak, co się stanie („Przenieś do „Obrazy””, „Do Kosza”, „Przywróć do…”, zielony „Kopiuj do… (import)”,
ciemnoczerwony „Nie można — …”), cel obrysowany akcentem. Decyduje **jedna tabela reguł** (źródło, cel) w przyborniku
(`k1_przeciaganie`, ta sama na pulpicie): z folderu — przeniesienie albo Kosz, z Kosza — przywrócenie do folderu,
z pendrive'a — import (kopia) do folderu, na Kosz — „Z pendrive'a możesz tylko skopiować pliki do K1 (import).”,
na pendrive — „Nie możesz: pendrive jest w K1 tylko do odczytu.”, stały folder z lewej — „Nie możesz: foldery
Pulpit, … są stałe.”, folder w samym sobie, ponad 8 poziomów, brak miejsca na import — odmowa z powodem. Przed Koszem
pytanie (D8), gdy elementów jest więcej niż jeden albo folder ma coś w środku: **okienko** w wyglądzie menu przy
miejscu upuszczenia („Przenieść 12 elementów do Kosza?” — „Przenieś do Kosza” / „Anuluj”); zajęta nazwa w folderze
docelowym: „W „Obrazy” jest już „IMG_0001.JPG”.” — „Zachowaj oba” (przenoszony dostaje „ (2)”, `DOK_PRZENIES` b = 1),
„Pomiń”, „Anuluj”; odmowa — okienko z „OK”. Delete i „Usuń” pytają tak samo. Prośby idą do skarbca po jednej
(`zbiorczo.c`), a stopka mówi na końcu, jak poszło („Przeniesiono 12 elementów do „Obrazy”.”, a gdy coś się nie udało —
powód słowami tabeli, `k1_prz_powod`). **Między oknami (0.11.0 krok 4, ADR 0052, D6: A):** z Plików na pulpit (Pulpit,
folder na pulpicie, Kosz — pulpit tylko mówi gdzie, robią Pliki), z pulpitu na Pliki (Pliki rysują kartę i przenoszą do
folderu pod kursorem albo pokazanego) i na okno sesji przeglądarki (kopia plików, najwyżej 8, bez folderów — `DOK_DO_STREFY`
„upuść”); prowadzi ekran. **Ctrl przy puszczeniu — kopia** plików (`kopia.c`: kawałkami przez skarbiec, wolna nazwa
„nazwa (2)”, pochodzenie zostaje; foldery — odmowa), także w obrębie okna. Moduły: `main.c`
(okno, miejsce, lista, zaznaczenie), `wskaznik.c` (mysz i klawisze; 0.8.2 krok 6 — wydzielone z `main.c`),
`przeciaganie.c` (przeciąganie i jego okienka, też między oknami), `kopia.c` (kopia plików, 0.11.0), `zbiorczo.c` (jedno działanie na wielu), `przyciski.c` (przyciski
miejsca), `menu.c` (menu pod prawym przyciskiem i okienko), `rysuj.c` (lista, szczegóły, stopka), `dane.c` (skarbiec
i nadzorca), `pendrive.c` (pendrive i import — od 0.8.2 krok 6 także do folderu, na który upuszczono), `obrazy.c`
(miniatura i tapeta przez dekoder — od 0.8.2 przez wspólny `k1_dekodowanie` z przybornika; kanał do dekodera = 5. kanał
aplikacji, `K1_APL_KANALY`).

### Podgląd
(0.8.2 krok 4, ADR 0037, `src/aplikacje/podglad/`, UID 208) — **zdjęcie w osobnym oknie**, jak w Zdjęciach Windows.
Podwójne kliknięcie zdjęcia (rodzina „obrazy”: PNG, JPEG, GIF, BMP, WebP) w Plikach albo na pulpicie otwiera je tu —
Podgląd jest domyślną aplikacją zdjęć (`K1_OTWIERANIE`; inną można wybrać w Ustawienia → Aplikacje). Wygląd: szkic C
(decyzja właściciela D5, `docs/WYGLAD.md`) — okno 960 × 640, zdjęcie na całym ciemnym obszarze, dopasowane do okna
(nigdy powiększone ponad 100 %); w lewym górnym rogu etykieta: nazwa, wymiary zdjęcia, rozmiar, data zmiany
i pochodzenie („Zachód.jpg · 4000 × 2667 · 2,4 MB · 10.11.2026 18:42 · z pendrive'a”); na dole pływający pasek:
**‹** „3 z 27” **›** (kolejność jak w Plikach — po nazwie; po ostatnim pierwsze), **−** **+** (przybliżenie: 1,5×, 2×,
3×, 4×… dopasowanego zdjęcia, z krótką animacją, najwyżej do 4 pikseli ekranu na piksel obrazu; przybliżone zdjęcie
przesuwa się przeciągnięciem myszą), **„Otwórz…”**, **„Obróć”**, **„Ustaw jako tapetę”**, **„Do Kosza”**. W opisie
ekranu (ADR 0045) okrągłe przyciski to „Poprzednie zdjęcie”, „Następne zdjęcie”, „Pomniejsz” i „Powiększ” (od 0.21.0).
Klawisze: ← / → (poprzednie / następne), Home / End, **+** / **−** (przybliż / oddal), **0** (dopasuj), **R** (obrót widoku o 90° w prawo — pliku nie zmienia), **Delete**
(do Kosza bez pytania — decyzja D2; potem następne zdjęcie), **Ctrl+O** („Otwórz…”: okno wyboru pliku z samymi
zdjęciami). Uruchomiony z menu Start pokazuje „Otwórz zdjęcie z Plików albo przyciskiem „Otwórz…” (Ctrl+O).”
Zdjęcia nie da się odczytać: „Tego zdjęcia nie da się odczytać.”, ponad 100 Mpx: „Zdjęcie ma 150 Mpx — K1 pokazuje do
100 Mpx.”, plik ponad 128 MB: „Plik jest za duży — K1 pokazuje zdjęcia do 128 MB.” Podgląd **widzi tylko zdjęcia
folderów, z których użytkownik w nim coś otworzył** (prawa w skarbcu: `Z_OBRAZY_FOLDERU`), tylko do odczytu i do
Kosza; nie dekoduje zdjęć sam — robi to `dekoder` w osobnej klatce (`k1_dekodowanie`, jak w Plikach; obraz najwyżej
1600 × 1600, obrót, dopasowanie i przybliżenie u siebie: `k1_skaluj`). Moduły: `main.c` (okno, pływający pasek, etykieta, klawisze, mysz), `dane.c`
(skarbiec, plik do otwarcia, Kosz, okno wyboru), `obraz.c` (dekoder, tapeta), `widok.c` (obrót, dopasowanie, przybliżenie z animacją, przeciąganie), `kolejnosc.c` (kolejność zdjęć —
czyste funkcje, test na hoście), `skala.c` (0.8.5: szybka droga — kopie zdjęcia 800 i 400 px, próbkowanie
dwuliniowe w liczbach stałoprzecinkowych; czyste funkcje, test na hoście).

**Płynność (0.8.5 krok 2).** Przybliżanie i przesuwanie tylko zmieniają stan widoku; piksele liczą się raz na klatkę,
przy rysowaniu okna. W ruchu (animacja, przeciąganie) widok powstaje z najmniejszej kopii zdjęcia, która ma jeszcze co
najmniej piksel na piksel ekranu (zdjęcie, połowa, ćwiartka — liczone raz po dekodowaniu i po obrocie), szybkim
próbkowaniem; 0,12 s po ostatnim ruchu — raz dokładnym filtrem `k1_skaluj` (ostro jak w 0.8.2). Animacja idzie za
zegarem, nie za klatkami: przy wolnej klatce przeskakuje. Kolejne „+” w trakcie animacji idą od poziomu docelowego.
Nieprzezroczyste zdjęcie kopiuje się wierszami (bez mieszania), ciemne tło rysuje się tylko wokół niego. Pomiar na
hoście (`make build/obj/pomiar_podgladu`, zdjęcie 1600 × 1600, -O2): klatka dokładnie 14–26 ms, szybko 1,6–2,6 ms
(ok. 12 %); tło okna z zaokrągleniem 4,8 → 0,6 ms (`k1_zaokraglony` nie liczy odległości we wnętrzu — obraz ten sam co
do bitu, `test_przybornik`; zyskuje każde okno). Log po każdym ruchu (najwyżej raz na ruch): „ruch: klatek n w t ms,
najdłuższa x ms, ostra y ms”.

### Sklep
(0.14.0 krok 2a, ADR 0066 pkt 5, `src/aplikacje/sklep/`, UID 209, profil 26) — **aplikacje ze Sklepu**: obce aplikacje,
każda w swojej strefie (Discord od kroku 3). Okno 720 × 520, wygląd: szkic B „Kafelki” (decyzja właściciela D2,
`docs/WYGLAD.md`), prawa strona od 0.14.4 według szkicu A „dwa panele” (wybór właściciela 2026-12-03, ADR 0073): z lewej
tytuł „Sklep” i kafelki aplikacji (ikona w kolorze aplikacji, nazwa, stan jednym słowem), z prawej szczegóły wybranej —
ikona, nazwa, wiersz z menu Start, **przycisk zawsze w tym samym miejscu** (**„Zainstaluj”** — wyszarzony, gdy obraz czeka
albo potrzebny nowszy K1; pasek „Pobieram… N %”; **„Otwórz”** i **„Usuń”**; „Usuwam…”) i pod nim jeden wiersz: ile się
pobierze („Teraz N MB, przy pierwszym otwarciu ok. M MB”), dlaczego czekać („Gotowa za N min…”, „Potrzebna nowsza wersja
K1…”), gdzie jest zainstalowana aplikacja albo co poszło źle (brak miejsca, pobieranie, uszkodzony obraz); dalej cały opis
(zawijany) i w dwóch kolumnach „Ma dostęp do” (słowa z tabeli `K1_ZGODY` — tylko zgody z wiersza
aplikacji w K1), „Nie ma dostępu do”, „Po zamknięciu”, „Pamięć na start”. Pod kafelkami — stan katalogu
(„Sprawdzam Sklep…”, „Brak internetu” (decyzja właściciela 2026-12-02), „Nie udało się sprawdzić Sklepu.”). **„Usuń”** pyta
„Usunąć aplikację …?” z polem **„Usuń też dane aplikacji”** (logowanie i ustawienia — dysk strefy w skarbcu), domyślnie
odznaczonym (D3: A — po ponownej instalacji jesteś dalej zalogowany); Esc albo kliknięcie obok = Anuluj. Pierwsza aplikacja
to **Discord** (0.14.0 krok 3, ADR 0070: ikona — logo Discorda, D4). Gdy Sklep nie zna jeszcze żadnej aplikacji (brak
katalogu: bez internetu albo przed pierwszym sprawdzeniem), z prawej jest tylko krótka informacja „Aplikacje pojawią się
tutaj, gdy K1 sprawdzi Sklep” (kafelek „Wkrótce” z kroku 2a usunięty).
Okno nie widzi katalogu, obrazu, adresu ani ścieżki: wszystko wie od nadzorcy (fd 4, `KANAL_SKLEPU`: `SKLEP_STAN` — stan aplikacji, `SKLEP_KATALOG` — stan katalogu) i prosi tylko o trzy
rzeczy po kliknięciu (`URUCHOM_STREFE` c = `INSTALUJ` / `USUN`, d = 1 — z danymi; c = 0 — „Otwórz”, tylko zainstalowaną
aplikację ze Sklepu). Zainstalowana aplikacja jest w menu Start i — po instalacji — na dolnym pasku (D2; odpina się jak
każda), usunięta znika z paska i pulpitu (gui `sklep.c`). Jak to działa pod spodem: `docs/komponenty/sklep.md`. Moduły:
`main.c` (stan od nadzorcy, mysz, klawisze), `widok.c` (lista, przyciski, okienko pytania; układ w stałych `sklep.h`),
`karta.c` (karta wybranej aplikacji i pusty Sklep). W menu Start
(nie na pasku przy pierwszym starcie). Opis ekranu: wiersze listy (`K1_EL_KAFELEK`, nazwa aplikacji z wiersza), przyciski,
pole „Usuń też dane aplikacji”; postęp pobierania („Postęp pobierania”, „Postęp na liście”) i rozmiar aplikacji — miejsca zmienne.
0.24.1 (życzenie właściciela z 2026-12-19: „obecny jest bardzo toporny”) — nowy wygląd, okno 760 × 520: z lewej tytuł
„Sklep” z podpisem „Każda aplikacja w swojej strefie”, **lista aplikacji** (wiersz: ikona 36 px, nazwa, stan; wybrany
wiersz jak wybrana plakietka Zasobów — tło, obwódka, kreska w akcencie) i u dołu stan katalogu; z prawej **karta
aplikacji** (zaokrąglone tło): duża ikona, nazwa, wiersz z menu Start, przycisk w stałym miejscu i jedno zdanie pod nim,
trzy pola **„Rozmiar”**, **„Pamięć na start”**, **„Po zamknięciu”**, opis, a na dole dwie kolumny **„Może używać”**
(zgody z ✓ w akcencie) i **„Nigdy nie dostanie”** (pliki, których jej nie dasz, kamera, ekran i inne okna — z ✕).
Bez katalogu — wyśrodkowany znak Sklepu w kole i „Aplikacje do zainstalowania” z dwoma zdaniami.

### Muzyka
(0.17.5, ADR 0084, `src/aplikacje/muzyka/`, UID 210, profil 28) — **muzyka użytkownika**: prosta biblioteka i odtwarzacz.
Formaty: MP3, FLAC, WAV, Ogg Vorbis (rodzina „muzyka” w `K1_TYPY`; skarbiec rozpoznaje je po treści). Okno 960 × 640:
na górze „Biblioteka” z podsumowaniem („12 utworów · 3 albumy · 54 min”; poniżej minuty — sekundy) i przycisk
**„Otwórz…”**; kolumny #, Tytuł, Wykonawca, Jakość, Czas; utwory pogrupowane w albumy (nagłówek: album, pod nim wykonawca
i rok), kolejność: wykonawca, album, numer utworu, tytuł (A–Z jak a–z, jak w Plikach). Utwór bez tagów stoi tam, gdzie
jego zastępcze nazwy: „Nieznany wykonawca”, „Bez albumu”, tytuł — nazwa pliku bez rozszerzenia. Na dole odtwarzacz:
z lewej tytuł i „wykonawca · album”, w środku **⏮ ⏯ ⏭** i pasek postępu (część już zdekodowana — jaśniej; przeciągnięcie
przewija po puszczeniu), z prawej plakietka jakości i „FLAC · 24 bity · 96 kHz”.

**Plakietki jakości** (jak w Apple Music; tabela `K1_MUZ_JAKOSCI`, `k1_muz_jakosc`): **„Hi-Res Lossless”** — plik
bezstratny (FLAC, WAV) z co najmniej 24 bitami i częstotliwością ponad 48 kHz (wypełniona kolorem akcentu); **„Lossless”**
— plik bezstratny z co najmniej 16 bitami (obrys). MP3 i Ogg Vorbis — bez plakietki. Plakietka mówi o pliku: usługa dźwięku
gra 48 kHz (ADR 0054, 0055), więc plik 96 kHz przechodzi przez filtr dekodera muzyki do 48 kHz, a 24 bity docierają do
karty w całości, gdy karta je przyjmuje (format F32 pierścienia).

**Biblioteka** to pliki muzyki z folderu **Muzyka** (i folderów w nim) oraz z folderów plików, które użytkownik otworzył
w Muzyce (prawa w skarbcu: `Z_MUZYKA` — tylko lista i odczyt, `komponenty/skarbiec.md`). Opisy (tagi, długość, jakość)
daje dekoder muzyki w trybie OPIS, plik po pliku, z pierwszego kawałka pliku (1 MiB); trzymane tylko, póki okno jest
otwarte. Utwór, którego dekoder nie umie odczytać, jest wyszarzony, bez plakietki, z „–” zamiast czasu.

**Granie.** Kliknięcie utworu (albo nagłówka albumu — jego pierwszy utwór), podwójne kliknięcie pliku muzyki w Plikach
lub na pulpicie (Muzyka jest domyślną aplikacją rodziny „muzyka”, `K1_OTWIERANIE`), „Otwórz…” (Ctrl+O: okno wyboru pliku
z samą muzyką). Dekoder w trybie GRAJ daje próbki w częściach (pierwsza 2 s — gra od razu, potem po 30 s); Muzyka kopiuje
je do swojego pierścienia (F32, 48 kHz) u usługi dźwięku (klient „Muzyka”, `komponenty/dzwiek.md`). Po końcu utworu —
następny w kolejności biblioteki; po ostatnim — pauza na początku. Klawisze: **Spacja** (i klawisz ⏯ klawiatury)
pauza / dalej, **← / →** 10 s wstecz / naprzód, **Ctrl+← / Ctrl+→** (i ⏮ ⏭ klawiatury) poprzedni / następny (poprzedni
po 3 s utworu — jego początek), **PageUp / PageDown** lista, **Ctrl+O** „Otwórz…”. Komunikaty nad odtwarzaczem: „Ten plik
jest uszkodzony albo niepełny.”, „Tego pliku nie da się odtworzyć: K1 nie zna takiej muzyki.”, „Ten utwór jest za długi.
Muzyka odtwarza utwory do 20 minut.”, „Ten utwór jest za duży dla Muzyki.”. Pusta biblioteka: „Tu będzie Twoja muzyka”
i jak ją dodać.

Muzyka **nie czyta ani bajtu pliku muzyki**: kawałki od skarbca (`DOK_CZYTAJ` → `DOK_TRESC`) przekazuje dekoderowi bez
czytania; z powrotem sprawdza opis pole po polu (`k1_muz_opis_czytaj`) i rozmiar oraz pieczęcie każdej części próbek.
Nazwy, tagi i treść nigdy nie trafiają do logu (tylko numery utworów, typ, plakietka, sekundy). W menu Start (nie na
pasku przy pierwszym starcie — jak Podgląd). Moduły: `main.c` (okno, klawisze, mysz), `lista.c` (biblioteka na ekranie,
przewijanie, kliknięcia), `odtwarzacz.c` (odtwarzacz, plakietki), `biblioteka.c` (skarbiec, plik do otwarcia, opisy),
`dekoder.c` (dekoder muzyki: jedna prośba naraz, 10 s na odpowiedź), `granie.c` (części próbek, pierścień, pauza,
przewijanie, następny), `kolejnosc.c` (kolejność i nazwy zastępcze — czyste funkcje, test na hoście). Opis ekranu:
„album N”, „utwór N” (numer w kolejności — nigdy tytuł), „Otwórz…”, „Poprzedni”, „Odtwórz” / „Wstrzymaj”, „Następny”;
podsumowanie, postęp, utwór i jakość — miejsca zmienne.

## Granica zaufania
Klienci ekranu w roli **aplikacja**: tylko własne okna. Ustawienia jako jedyna mogą zmieniać
ustawienia (ekran sprawdza rolę i UID) — poza domyślną aplikacją typu pliku, którą od 0.8.2 zmieniają też Pliki
(„Zawsze otwieraj tą aplikacją”). Treść notatki nigdy nie trafia do logu (tylko długość).

## Uprawnienia
| Aplikacja | UID | seccomp (poza bazą) | Landlock | cgroup |
|---|---|---|---|---|
| Zegar | 200 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Notatki | 201 | `memfd_create`, `ftruncate` (od 0.5.6 bez plików) | brak ścieżek | 32 MiB, 1 proces |
| Ustawienia | 202 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Zasoby | 203 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Instalator | 204 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Kalkulator | 205 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Pliki | 206 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Wybór pliku | 207 | `memfd_create`, `ftruncate` | brak ścieżek | 32 MiB, 1 proces |
| Podgląd | 208 | `memfd_create`, `ftruncate` | brak ścieżek | 96 MiB (obraz do przybliżania: 1600 × 1600 i jego obrót), 1 proces |
| Muzyka | 210 | `memfd_create`, `ftruncate` | brak ścieżek | 64 MiB (pierścień i okno; części próbek liczą się w cgroup dekodera muzyki), 1 proces |

## Wejścia i wyjścia
fd 3: kanał do ekranu. Okno: memfd (ADR 0008). Notatki: fd 4 — kanał do skarbca: od 0.8.0 `DOK_*` — tylko
własne pliki i pliki dane przez użytkownika (tabela praw w skarbcu), `DOK_WYBIERZ` → `DOK_WYBRANY`; stare obiekty
1–33 tylko do przeniesienia (`SKARB_CZYTAJ`, `SKARB_USUN`); fd 5 — od nadzorcy, jednokierunkowo: `PLIK_OTWORZ`
(obiekt = plik otwarty w Notatkach z Plików albo z pulpitu). Wybór pliku: fd 4 — kanał do skarbca (lista nazw,
`DOK_PROSBA`, `DOK_WYBRANO`). Zegar (0.20.5): fd 4 — kanał do skarbca, tylko obiekt `K1_OB_MIASTO` (miasto drugiego
zegara; `SKARB_CZYTAJ`, `SKARB_ZAPISZ`). Zasoby: fd 4 —
kanał od nadzorcy (`ZASOBY_SYSTEM`, `ZASOBY_USLUGA`, od 0.6.3 `BATERIA_POMIAR` (do 0.11.8 `ZASOBY_BATERIA`), od 0.10.10 `ZASOBY_KARTA`: a = obciążenie
karty ‰, b = taktowanie MHz, c = najwyższe MHz, d = pobór mocy karty mW — każde −1, gdy nieznane; e = bity sesji rysujących
kartą; od 0.24.0 `ZASOBY_SIEC`: a = pobieranie KiB/s, b = wysyłanie KiB/s, c = prędkość łącza Mb/s — 0 bez połączenia,
−1 nieznana —, d = rodzaj łącza `K1_SIEC_LACZE_*`: brak dokładnie przy c = 0, kabel, Wi-Fi; od 0.24.1 `ZASOBY_SPRZET`:
a, b = producent i urządzenie PCI mierzonej karty graficznej (od 0.24.2 a = b = 0), c, d = karty sieciowej (0 —
nieznana), e = bity `K1_SPRZET_SIEC_USB`, `K1_SPRZET_SIEC_WIFI`; od 0.24.2 `ZASOBY_KARTY` — jeden na kartę graficzną: a = jej
numer 0…e−1 (0 — karta `ZASOBY_KARTA`), b = producent PCI 1…0xffff, c = urządzenie, d = rewizja 0…255, e = ile kart
1…`K1_ZASOBY_KARTY_MAKS` (2) — i `ZASOBY_KARTA_INNA` dla pozostałych: a = numer 1…, b = obciążenie ‰, c = taktowanie MHz,
d = najwyższe MHz — każde −1, gdy nieznane —, e = 0; `ZASOBY_KARTA_STAN` dla każdej: a = numer, b = `K1_KARTA_STAN_*`
(działa, śpi, śpi bez prądu, bez sterownika), c = `K1_KARTA_POW_*` (dlaczego), d = 1, gdy usypianie jest wyłączone
(`power/control` = `on`), e = 0; od 0.25.5 `STREFA_KARTA` — jeden na sesję z szybką grafiką przed
`ZASOBY_KARTA` tej samej sekundy, opis w `strefa.md`), aplikacja nie może do niego pisać.
Ustawienia: lista trybów ekranu (`K1_KOM_TRYB`) dostaje tylko ona; od 0.5.5 fd 4 — kanał od nadzorcy
(`BATERIA`, `BATERIA_HIST`: do 16 próbek po 1 bajcie w komunikacie), jednokierunkowy, nadawca UID 0; od 0.9.0 ten sam
kanał: `SIEC_STAN`, `SIEC_KARTA`, `SIEC_SZCZEGOLY`, `SIEC_STEROWNIK`, `SIEC_ADRESY` (sekcja Sieć; `komponenty/siec.md`), `ENERGIA_STAN` (wybrany plan, plan w mocy, usypianie drugiej karty, ile kart, co ten
komputer pozwala zmienić: `K1_ENERGIA_FL_*`), `ZASOBY_KARTY` i `ZASOBY_KARTA_STAN` (Bateria → Zasilanie), a w drugą stronę
`ENERGIA_USTAW` (a = co: plan albo usypianie, b = wybór) i `SIEC_SZUKAJ` (od 0.18.0
`USTAWIENIA_MIEJSCE` a = SIEC — przycisk „Ustawienia sieci” okienka sieci na górnym pasku — otwiera sekcję Sieć); od
0.9.1 `WIFI_STAN`, `WIFI_SIEC`, `WIFI_NAZWA` — i ten kanał działa w obie strony: Ustawienia wysyłają `WIFI_WLACZ`
(przełącznik radia) i `WIFI_SZUKAJ` (gdy pokazują listę sieci); nadzorca sprawdza UID nadawcy. Od 0.9.1 krok 2: `WIFI_POLACZENIE`
(stan połączenia, zapamiętane sieci) i fd 6 — kanał prosto do usługi siec (`KANAL_DO_SIECI`, jednokierunkowy; siec sprawdza
UID Ustawień): hasło Wi-Fi i wybór sieci.
Bez kanału (zamknięty) reszta Ustawień działa.
Pliki (0.8.0): fd 4 — kanał do skarbca z prawami do wszystkich plików użytkownika (i do niczego więcej: obiekty
innych aplikacji są dla Plików niewidoczne), komunikaty `DOK_*` (`komponenty/skarbiec.md`); fd 5 — od nadzorcy,
jednokierunkowo: `PLIKI_POKAZ` (a = plik albo folder do pokazania, b = `K1_PLIKI_*`: 1 Kosz, 2 — od 0.8.2 — pole nowej
nazwy pliku a, „Zmień nazwę” w menu pulpitu), gdy pulpit otwiera Pliki przy pliku albo Koszu (`URUCHOM` z miejscem —
tylko dla Plików). Lista ze skarbca sprawdzana wpis po wpisie
(`k1_dok_lista_czytaj`); nazwy i treść nigdy nie trafiają do logu (tylko liczby). Od 0.8.0 krok 3: fd 6 — od
nadzorcy `PENDRIVE` (jest / nie ma), `PENDRIVE_KANAL` (kanał do czytnika); do nadzorcy `PENDRIVE_OTWORZ`. Kanał do
czytnika: `PEN_*` (`komponenty/czytnik.md`); plik z pendrive'a idzie do skarbca w memfd od czytnika, bez czytania
(`DOK_NOWY` z pochodzeniem — prawo tylko Plików).
Podgląd (0.8.2): fd 4 — kanał do skarbca (`DOK_SPIS`, `DOK_CZYTAJ` kawałkami dla dekodera, `DOK_KOSZ`, `DOK_WYBIERZ` z
rodziną „obrazy”; tylko zdjęcia folderów otwartych w nim); fd 5 — od nadzorcy, jednokierunkowo: `PLIK_OTWORZ`; fd 6 —
do nadzorcy `DEKODER`, od nadzorcy `DEKODER_KANAL` (kanał do nowego dekodera: `DEK_*`, `komponenty/dekoder.md`).
Zdjęcie na tapetę: `TAPETA_ZDJECIE` do ekranu (memfd od dekodera, bez czytania), jak z Plików.
Muzyka (0.17.5): fd 4 — kanał do skarbca (`DOK_SPIS`/`DOK_LISTA` — tylko muzyka z `Z_MUZYKA`, `DOK_CZYTAJ` kawałkami dla
dekodera muzyki, `DOK_WYBIERZ` z rodziną „muzyka”); fd 5 — od nadzorcy, jednokierunkowo: `PLIK_OTWORZ`; fd 6 — do nadzorcy
`MUZYKA_DEKODER`, od nadzorcy `MUZYKA_KANAL` (kanał do nowego dekodera muzyki: `DEKM_*`, `komponenty/dekoder_muzyki.md`)
i `DZWIEK_KANAL` (kanał do usługi dźwięku, klient „Muzyka”).

## Obsługa błędów
Zamknięcie okna (×) albo kanału → koniec procesu; aplikacje nie są restartowane (test).
Błąd zapisu notatki → komunikat w oknie i w logu.

## Testy
| Test | Rodzaj |
|---|---|
| `test-m4.sh`: Notatki — „Zażółć K1” (AltGr), zapis 9 znaków, tekst na zrzucie, przeciąganie okna | funkcjonalny |
| `test-m4.sh` (0.5.8): druga notatka, po ponownym starcie obie (ostatnio zmieniona na górze), otwarcie drugiej, usunięcie z potwierdzeniem | funkcjonalny |
| `test-m4.sh`: Zegar — tarcza na zrzucie, strzałka drugiego zegara zmienia miasto, po ponownym otwarciu miasto ze skarbca; Ustawienia — ciemny motyw i tapeta na zrzucie | funkcjonalny |
| `test-m5.sh`: Ustawienia → Bateria — historia od nadzorcy (≥ 2 próbki), linia wykresu na całą szerokość na zrzucie `m5-bateria.png` | funkcjonalny |
| `test-m4.sh`: Ustawienia → Ekran — zmiana skali na 125 % i rozdzielczości z list rozwijanych (zrzut w nowym rozmiarze, pulpit ułożony od nowa; 125 % na 1024 × 768 wyszarzone); Zasoby — dane od nadzorcy, wykres pamięci na zrzucie | funkcjonalny |
| w systemie: klatki aplikacji (od 0.8.0 także Pliki: UID, brak plików i urządzeń) | funkcjonalny |
| w systemie: próby w klatkach (także Notatki: `open` zablokowane, dysk niedostępny) | negatywny |
| `test-m4.sh`: notatka wraca po wyłączeniu i ponownym starcie z tym samym dyskiem danych | funkcjonalny |
| w systemie: zabita aplikacja nie wraca sama | negatywny |
| `test-m4.sh` (0.8.0): Pliki — nowy folder, zmiana nazwy na klawiaturze, zajęta nazwa, wejście do folderu i „w górę”, Kosz (usuń, przywróć, usuń na zawsze z pytaniem, opróżnij), pliki po ponownym starcie; zrzut `m4-pliki.png` | funkcjonalny |
| host: `test_dokumenty` (skarbiec), `test_komunikat` (`DOK_*`, `PLIKI_POKAZ`), `fuzz_dokument` (lista) | jednostkowy / negatywny / fuzzing |
| host (0.8.0, ADR 0030): `test_dokumenty` — prawa Notatek (tylko własne pliki, nowy plik tylko w swoim folderze, Kosz tylko dla własnych), „Otwórz w…” (pulpit: tylko folder Pulpit; zły typ — odmowa), okno wyboru (jedna prośba naraz, tylko nazwy, folder i zły typ odrzucone, zamknięte okno = anulowanie, dostęp znika z aplikacją); `test_komunikat` — `DOK_OTWORZ`, `DOK_WYBIERZ`, `DOK_WYBRANO`, `DOK_WYBRANY`, `DOK_PROSBA`, `SKARB_URUCHOM`, `PLIK_OTWORZ`, `POKAZ_APL`, domyślne aplikacje | jednostkowy / negatywny |
| `test-pliki.sh` (0.8.0, krok 2): notatki jako pliki (od 0.9.0 dysk z `notatki_w_plikach`; wcześniej przeniesienie starych notatek), nazwa za pierwszym wierszem, okno wyboru pliku (wybór i „Anuluj”), Ustawienia → Aplikacje; od 0.8.2 krok 5: menu pod prawym przyciskiem w Plikach → „Otwórz za pomocą” → Notatki, „Zmień nazwę” z menu pulpitu (Pliki z polem nazwy) | funkcjonalny |
| host (0.8.2 krok 6): `test_przeciaganie` — każda para źródło/cel tabeli reguł, warunki (ten sam folder, w samym sobie, za głęboko, brak miejsca), pytanie przed Koszem (D8), okienka (pytanie, nazwa zajęta, odmowa), powody wyników skarbca, zaznaczanie (klik, Ctrl, Shift, Ctrl+A, 16 384 elementy), rysowanie na brzegach obrazu; `test_menu` — menu wielu zaznaczonych | jednostkowy |
| `test-pliki.sh` (0.8.2 krok 6): folder przeciągnięty na folder, Ctrl+klik, dwa na Kosz z pytaniem i „Przenieś do Kosza”, z Kosza na folder z lewej, stały folder na Kosz (odmowa); na pulpicie folder na folder i na Kosz z pytaniem; `test-pendrive.sh`: plik z pendrive'a na Kosz (odmowa), na „Obrazy” (import tam); zrzuty `pliki-7…12-*.png`, `pendrive-5a-tylko-import.png` | funkcjonalny |
| host (0.8.2 krok 5): `test_menu` — wiersze menu pliku dla każdego typu i miejsca (Pliki, pulpit, Kosz, pendrive), „Otwórz za pomocą” (bez Plików, ✓ przy tej, która otwiera, „Zawsze otwieraj” od dwóch aplikacji), komunikat bez aplikacji, położenie i trafienie, rysowanie na brzegach obrazu | jednostkowy |
| `test-pendrive.sh` (0.8.2 krok 5): podwójne kliknięcie pliku bez aplikacji (film) → stopka; menu pliku bez „Otwórz” | funkcjonalny / negatywny |
| host: `test_przybornik` — czas polski (zmiany czasu), układ PL, UTF-8, rysowanie na krawędziach | jednostkowy |
| host (0.8.2 krok 4, ADR 0037): `test_podglad` — kolejność zdjęć, ← / →, zdjęcie po Koszu, „3 z 27”; `test_dokumenty` — prawa Podglądu (bez gestu nic, tylko zdjęcia folderu, tylko odczyt i Kosz, okno wyboru z rodziną „obrazy”, po zamknięciu nic) | jednostkowy / negatywny |
| host (0.8.5 krok 2): `test_podglad` — wybór kopii, połowa zdjęcia (średnia 2 × 2), próbkowanie 1:1 i 2×, wycinek za brzegiem (ASan), przezroczystość; `test_przybornik` — zaokrąglone prostokąty i obrysy bit w bit jak w 0.8.3 (400 losowych); `pomiar_podgladu` — czasy klatek (nie w testach) | jednostkowy / pomiar |
| `test-pendrive.sh` (0.8.5 krok 2): 20 × „+” i 20 × „−” bez czekania, przeciąganie 20 ruchami — 400 % i z powrotem 100 %, log „ruch: klatek…”, zrzut; okno odpowiada dalej (←, ‹, Delete…) | funkcjonalny |
| `test-pendrive.sh` (0.8.2 krok 4): Podgląd — dwuklik zdjęcia w Plikach, „zdjęcie 4 z 10” w klatce UID 208, kolor na zrzucie, R (widok 60×80), ← uszkodzone (komunikat), ‹ PNG, Delete → Kosz i następne zdjęcie, Ctrl+O → okno wyboru (obrazy), „Ustaw jako tapetę”, × ; + i − (150 % → 100 %, kolor na zrzucie) | funkcjonalny / negatywny |
| host (0.17.5, ADR 0084): `test_muzyka_aplikacja` — kolejność biblioteki (wykonawca, album, numer przed brakiem numeru, tytuł, nazwa pliku; A–Z jak a–z), nazwy zastępcze, szczegóły jakości („FLAC · 24 bity · 96 kHz”, „44,1 kHz”) | jednostkowy |
| `test-muzyka.sh` (0.17.5): Muzyka z menu Start, biblioteka 4 utworów (3 albumy) z dysku K1-DANE, uszkodzony FLAC — komunikat, ton WAV 24 bity / 96 kHz z plakietką „Hi-Res Lossless”, Spacja (pauza), „Odtwórz”, koniec utworu; w pliku WAV karty QEMU ton 1 kHz ok. 20 s | funkcjonalny / negatywny |
| w systemie: klatka Muzyki (`t_klatki`) i próba w niej (`t_proby`) | funkcjonalny / negatywny |
