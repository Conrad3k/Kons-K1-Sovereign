# Komponent: skarbiec (zaszyfrowany magazyn danych)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście (magazyn z przerwami prądu, pliki, prawa, fuzzing), w systemie i w QEMU (dysk, pendrive, stary i pełny magazyn) |
| **Decyzje** | ADR 0015 (szyfrowanie), 0017 i 0061 (hasło), 0029 i 0030 (pliki, dostęp po geście), 0034 (limity, rezerwa), 0036 (format na dysku), 0042 i 0066 (dyski stref, obrazy aplikacji), 0057 (TPM), 0097 (zapisy paczkami), 0099 (szyfr wektorowy, zwalnianie miejsca) |

| Kod (`src/skarbiec/`) | Co robi |
|---|---|
| `main.c`, `zalegle.c` | pętla, klienci, zapisy paczkami; odpowiedzi, których klient jeszcze nie odebrał |
| `obiekty.c` | obiekty według właściciela i nazwy: na dysku albo w pamięci |
| `magazyn.c`, `naglowek.c`, `odcinki.c`, `spis.c` | format na dysku |
| `szyfr.c` | XChaCha20-Poly1305 w AVX2 albo SSE2, bajt w bajt jak Monocypher |
| `przerwy.c`, `miejsce.c` | porządkowanie w przerwach; miejsce na pliki |
| `haslo.c`, `klucz_sen.c`, `epoka.c` | hasło; klucz wymazany na czas snu; stan magazynu dla TPM |
| `dokumenty.c`, `dok_*.c`, `dostep.c` | pliki, foldery, Kosz, prawa klientów |
| `strefy.c` | dyski sesji i obrazy aplikacji ze Sklepu |

Klient dla innych programów: `src/wspolne/k1_skarb_klient.c`; wpis pliku i jego typy: `k1_dokument.{h,c}`; zasady nazw:
`k1_nazwy.c`.

## Cel
Trwałe, zaszyfrowane dane użytkownika: ustawienia, pliki i foldery, notatki, rozmieszczenie pulpitu, historia baterii, sieci
Wi-Fi, dyski sesji i aplikacje ze Sklepu. Jedyny proces z dostępem do partycji danych (GPT „K1-DANE”).

## Granica zaufania
Wejście: zawartość partycji (mógł ją zmienić ktoś z nośnikiem w ręku) i komunikaty klientów. Każdy rekord na dysku jest
uwierzytelniony — zmiana to odmowa, nie śmieci. Klient widzi tylko obiekty swojego właściciela, a właściciela kanału podaje
nadzorca, nie klient; każdy pakiet ma sprawdzany UID nadawcy.

## Uprawnienia
UID 103, klatka: baza + `pread64`, `pwrite64`, `fdatasync` (partycja i memfd — innych plików nie ma), `getrandom`,
`memfd_create`, `sysinfo`; Landlock bez żadnej ścieżki; 320 MiB (Argon2id do 256 MiB), 1 proces, `RLIMIT_FSIZE` 24 MiB
(zapisu na urządzenie blokowe ten limit nie dotyczy).

## Wejścia i wyjścia
- **fd 3** — kanał sterujący nadzorcy: `SKARB_KLIENT` (właściciel, UID, czy K1-DANE jest na pendrivie, ile miejsca za nią)
  z końcem kanału klienta; prośby z tabeli niżej.
- **fd 4** — partycja K1-DANE. Którą: dysku wewnętrznego przed pendrive'em (na odwrót tylko przy pierwszym starcie pendrive'a z ekranem
  powitalnym, ADR 0106); przy dwóch dyskach wewnętrznych z K1-DANE — ta
  z dysku, z którego K1 wystartował, a gdy tego nie wiadomo — żadna (ADR 0076). Bez partycji obiekty są w pamięci (do 65 536,
  razem do 128 MiB) i znikają po wyłączeniu.
- **Kanały klientów** — obiekt to para (właściciel, numer): `SKARB_CZYTAJ`, `SKARB_ZAPISZ` (z zapieczętowanym memfd), `SKARB_USUN` →
  `SKARB_DANE` albo `SKARB_WYNIK` (wynik; tryb: dysk albo pamięć).

| Klient | Co trzyma |
|---|---|
| ekran | ustawienia, tapeta |
| gui | rozmieszczenie pulpitu; pliki folderu Pulpit; hasło (`SKARB_HASLO`) |
| Pliki, Notatki, Podgląd, Muzyka, Wybór pliku | pliki — według praw niżej |
| Ustawienia | miejsce i jego podział — same liczby |
| siec | zapamiętane sieci Wi-Fi |
| nadzorca | historia baterii, sesje, aktualizacje, plan zasilania; pliki ze stref; obrazy aplikacji |
| VMM strefy | dysk swojej sesji; czyta obraz swojej aplikacji |
| ekran hasła | tylko odblokowanie (`SKARB_ODBLOKUJ`): przy starcie otwiera magazyn, po śnie oddaje mu klucz, nad sesją zablokowaną „Zablokuj” tylko sprawdza hasło — zawsze z tym samym limitem prób; potem nadzorca dostaje `BLOKADA` a = 0 (ADR 0109, 0121) |

**Hasło** (ADR 0017): magazyn z hasłem jest zablokowany, póki ekran hasła go nie otworzy; do tej pory każda prośba dostaje „złe
hasło”. Zmienia je tylko pulpit (ekran zabezpieczeń). Od trzeciej złej próby rosnąca przerwa: 5 s … 5 min.

**Klucz na czas snu** (`klucz_sen.c`, ADR 0121): na `SKARB_KLUCZ` od nadzorcy skarbiec obsługuje to, co już czeka w kanałach (aż ucichną na 0,15 s,
najwyżej 3 s), wymazuje klucz i bufory z treścią i odpowiada `SKARB_KLUCZ` a = 1 (a = 0: magazyn bez hasła, klucz zostaje). Do dobrego hasła
odpowiada tylko ekranowi hasła: prośby innych czekają w ich kanałach, prośby nadzorcy (zegar, powiększenie) w skarbcu, a kompaktowanie i Kosz stoją.
Odczyt i zapis bez klucza odmawia sam magazyn, więc żaden rekord nie powstanie z pustym kluczem.

W logu są numery obiektów, rozmiary i wyniki — nigdy treść ani nazwy.

## Doręczanie (`zalegle.c`)
Skarbiec nigdy nie czeka na klienta i nie gubi odpowiedzi. Gdy kanał klienta jest pełny, odpowiedź czeka w skarbcu razem z memfd
i idzie po kolei, gdy kanał znów przyjmuje. „Pliki się zmieniły” czeka najwyżej raz. Dopóki coś czeka na klienta, skarbiec nie
bierze jego kolejnych próśb — inni są obsługiwani jak zwykle. Klient, który odszedł, traci to, co na niego czekało.

## Zapisy paczkami
Zapis pojedynczego obiektu to rekord, `fdatasync`, nagłówek, `fdatasync`. **Kawałki dysku sesji**, które już czekają w kanale
strefy, skarbiec zapisuje razem — do 16 w paczce, z jednym zatwierdzeniem dla całej (`k1_mag_paczka`). Odpowiedź
„zapisane” idzie dopiero po nim. Przerwa prądu w środku paczki zostawia stan sprzed niej; format się nie zmienia.
Tą samą drogą idzie usuwanie kawałków, których strefa już nie potrzebuje (jej usunięte pliki): miejsce wraca po
kompaktowaniu.

## Szyfr (`szyfr.c`)
Rekordy szyfruje XChaCha20-Poly1305: osiem bloków ChaCha20 naraz w AVX2, cztery w SSE2, Poly1305 w arytmetyce 64-bitowej.
Wynik jest co do bajtu ten sam co z Monocyphera, który zostaje wzorcem (`test_szyfr` porównuje każdą długość i oba warianty),
wyprowadza klucze i pieczętuje nagłówek. Wariant wybiera procesor przy starcie; log: `gotowy (…; szyfr: AVX2)`.

## Miejsce na pliki
- `SKARB_MIEJSCE`: ile zajęte, ile jest, ile plików i folderów (do 16 384 razem z Koszem), ile miejsca zostało za K1-DANE na
  pendrivie. Miejsce na pliki to ok. 90 % K1-DANE: reszta to zapas na porządkowanie i rezerwa dla systemu.
- **Rezerwa dla systemu** (ADR 0034): plik nie zajmie ostatnich 8 MiB (albo 2 % obszaru, najwyżej ćwierć) —
  `K1_DOK_BLAD_BRAK_MIEJSCA`. Ustawienia zapisują się dalej; Kosz i usuwanie działają zawsze.
- **Podział** (`SKARB_PODZIAL` → `SKARB_CZESC` dla każdej części z tabeli `K1_CZESCI`): foldery stałe, Kosz, Strefy (dyski
  sesji), Aplikacje (obrazy ze Sklepu), rezerwa. Tylko liczby — Ustawienia nie dostają nazw.
- **„Użyj całego pendrive'a na dane”** (`SKARB_POWIEKSZ`, tylko na kliknięcie; ADR 0033): nadzorca powiększa partycję, skarbiec
  dopisuje wolne odcinki za ostatnim. Przerwa prądu w dowolnym miejscu zostawia działający magazyn, a następny start kończy
  powiększenie.

## Pliki i foldery (ADR 0029)
Wspólny właściciel `K1_WL_DOKUMENTY`. Stałe foldery (Pulpit, Dokumenty, Obrazy, Muzyka, Wideo, Pobrane) nie mają obiektów;
wpisy użytkownika mają numery od 100:

| Obiekt | Co w nim jest |
|---|---|
| `m<numer>` | **wpis** (176 B): folder nadrzędny, rodzaj, typ, pochodzenie, twórca, generacja treści, rozmiar, czasy, nazwa (≤ 127 B UTF-8) |
| `t<numer>g<generacja>k<kawałek>` | **treść** po 1 MiB; plik do 4 GiB |
| `a<profil>` | numer folderu aplikacji (np. Dokumenty › Notatki) — znajdowany także po zmianie nazwy |
| `czas` | najpóźniejszy czas zegara, jaki skarbiec widział |

- **Zapis kawałkami** (`dok_zapis.c`): `DOK_NOWY` albo `DOK_ZAPISZ` z pierwszym kawałkiem, `DOK_KAWALEK`, na końcu
  `DOK_KONIEC` — dopiero wtedy powstaje wpis, potem znikają stare kawałki. Jeden kawałek w drodze, jeden zapis na kanał i na
  plik. Przerwany zapis — kawałki usunięte, stara treść nietknięta. Pamięć usług nie rośnie z wielkością pliku.
- **Przy otwarciu nic nie ginie** (`dok_wczytaj.c`): uszkodzony wpis skarbiec naprawia, gdy da się odczytać numer, rodzaj,
  rozmiar i generację, a treść jest na dysku. Wpis nie do naprawienia zostaje razem z treścią, a jego numeru nie dostaje nikt
  inny. Wpis bez folderu trafia do Dokumentów.
- **Typ** rozpoznaje skarbiec z zawartości (`K1_TYPY`), nigdy z nazwy (`k1_dok_typ`): z pierwszego kawałka treści czyta sygnaturę,
  a w paczkach ZIP i OLE2 — co jest w środku (dokument Worda i arkusz Excela mają ten sam początek). Pliki tekstowe (CSV, HTML, SVG)
  tylko, gdy początek nie zostawia wątpliwości; inaczej to tekst.
- **Nazwy** (`k1_nazwy.c`, te same w czytniku pendrive'a): jak w Windows, unikalne w folderze bez względu na wielkość liter;
  zajęta dostaje „ (2)”. Bez znaków niewidocznych, zmieniających kierunek i spacji na brzegach; litera ze znakiem diakrytycznym
  zawsze jako jedna litera, więc dwie wyglądające tak samo nazwy to ta sama nazwa. Do 8 poziomów folderów.
- **Kosz**: przywrócony plik wraca do swojego folderu (gdy go nie ma — do Dokumentów); „usuń na zawsze” tylko w Koszu; po 30
  dniach skarbiec usuwa sam.
- **Czas** (`dok_czas.c`): czasy wpisów nie są wcześniejsze niż budowa tej wersji K1 i najpóźniejszy widziany czas; przy złym
  zegarze Kosz niczego nie usuwa. Po ustawieniu zegara z internetu czasy w Koszu przesuwają się o tyle samo
  (`ZEGAR_PRZESUNIETY`).

**Prawa** — tabela w `dok_kanal.c`, wiersz na klienta. Wpis spoza zasięgu klienta to „nie ma”:

| Klient | Co może |
|---|---|
| Pliki | wszystko; tylko one nadają pochodzenie i czas (import z pendrive'a) |
| pulpit | folder Pulpit: nazwy i typy, Kosz, przeniesienie, nowy folder; bez treści. Pliki, które właśnie zapisała strefa albo użytkownik wybrał dla niej — tylko otwarcie i wysłanie do strefy |
| Notatki | pliki, które same utworzyły, i dane im przez użytkownika; nowe tylko w Dokumenty › Notatki |
| Podgląd | zdjęcia z folderów, w których leżą pliki dane mu przez użytkownika; także do Kosza |
| Muzyka | pliki muzyki z folderu Muzyka i z folderów plików danych jej przez użytkownika; tylko odczyt |
| Wybór pliku | lista bez Kosza i bez treści |
| nadzorca — pliki ze stref | nowy plik w Pobranych z pochodzeniem strefy (ADR 0052) |
| nadzorca — pliki do stref | pliki dane strefom przez użytkownika: odczyt, zapis nowej treści (pierwszy odkłada wersję sprzed otwarcia do Kosza), nowy plik obok |

**Dostęp po geście** (`dostep.c`, ADR 0030): „Otwórz za pomocą”, podwójne kliknięcie albo okno wyboru pliku daje aplikacji dostęp
do tego jednego pliku. Dostęp jest tylko w pamięci i znika z ostatnim kanałem aplikacji; najwyżej 64 pliki naraz. Aplikację
z plikiem uruchamia nadzorca (`SKARB_URUCHOM`).

## Dyski sesji i obrazy aplikacji (`strefy.c`)
| | Dysk sesji, która pamięta | Obraz aplikacji ze Sklepu |
|---|---|---|
| obiekt | `K1_OB_DYSK + i`, po 64 KiB (dysk do 4 GiB) | `K1_OB_OBRAZ + i`, po 1 MiB (do 1 GiB); `K1_OB_OBRAZ_SKROT` — linia obrazu |
| właściciel | profil strefy | profil strefy |
| czyta | VMM tej strefy | VMM tej strefy |
| pisze, usuwa | VMM tej strefy | tylko kanał obrazu nadzorcy (`SKARB_KLIENT` e = `K1_SKARB_KL_OBRAZ`) |
| znika | „Wyczyść dane sesji” (`SKARB_WYCZYSC`) | „Usuń” w Sklepie |

Inny klient nie nazwie takiego obiektu (`K1_MAG_ARG`), a sesje nie widzą dysków innych sesji. Kawałki nie biorą rezerwy dla
systemu i nie trafiają do logu po jednym. Linia obrazu jest zapisywana na końcu i usuwana na początku, więc połowa obrazu nigdy
nie jest „zainstalowana” (`sklep.md`).

## Komunikaty
| Komunikat | Kierunek | Pola |
|---|---|---|
| `DOK_SPIS` | klient → | lista wpisów, które klient widzi (odpowiedź `DOK_LISTA`) |
| `DOK_CZYTAJ` | klient → | obiekt = plik, a = najwyżej tyle bajtów (początek tekstu w szczegółach: 64 KiB; ≤ 1 MiB), b = od kawałka → `DOK_TRESC` |
| `DOK_NOWY` | klient → | obiekt = folder, a = plik / folder, b = długość nazwy, c = długość treści (≤ 1 MiB), d = pochodzenie (0: K1; inne — tylko z prawem `P_POCHODZENIE`: Pliki, import z pendrive'a, ADR 0031), e = 1 zapis w toku; memfd: nazwa + treść |
| `DOK_ZAPISZ` | klient → | obiekt = plik, a = długość (≤ 1 MiB), b = 1 zapis w toku, c = 1 dotychczasowa treść zostaje w Koszu, d = generacja, na której opiera się nowa (0: każda) — inna teraz → odmowa; memfd: nowa treść (nowa generacja). c i d tylko od nadzorcy, dla plików danych strefom |
| `DOK_KAWALEK` | klient → | następny kawałek zapisu w toku: a = długość 1…1 MiB; memfd → `DOK_WYNIK` |
| `DOK_KONIEC` | klient → | a = 0 koniec zapisu w toku (wpis), 1 porzucenie → `DOK_WYNIK` (c = numer nowego pliku) |
| `DOK_CZAS` | Pliki → | obiekt = plik z pochodzeniem innym niż K1 (import), a, b = czas „zmieniono” z pendrive'a (dwa pola, 1 s … koniec 2107 r.); tylko z prawem `P_POCHODZENIE` → `DOK_WYNIK`. Ponowny import tego samego pliku Pliki pomijają |
| `DOK_NAZWA` | klient → | obiekt = wpis, a = długość, b = 1: zajęta nazwa dostaje „ (2)” (0: odmowa); memfd: nowa nazwa |
| `DOK_PRZENIES` | klient → | obiekt = wpis, a = folder docelowy (nie do siebie, nie za głęboko), b = 1: zajęta nazwa dostaje „ (2)” — „Zachowaj oba” (0: odmowa `K1_DOK_BLAD_ZAJETA`) |
| `DOK_PRZYWROC` | klient → | obiekt = wpis w Koszu, a = 0: do swojego folderu (gdy go nie ma — do Dokumentów), a = folder: tam, gdzie go upuszczono (folder widoczny, nie w samym sobie, nie za głęboko — inaczej `K1_DOK_BLAD_MIEJSCE`); zajęta nazwa dostaje „ (2)” |
| `DOK_KOSZ`, `DOK_USUN` | klient → | obiekt = wpis (usuń: tylko z Kosza) |
| `DOK_OPROZNIJ` | klient → | wszystko z Kosza na zawsze |
| `DOK_LISTA` | → klient | a = długość, b = liczba wpisów; memfd: „K1D1”, liczba, w Koszu, wpisy |
| `DOK_TRESC` | → klient | obiekt = plik, a = wysłane bajty, b = kawałek, c, d = cały rozmiar (dwa pola, do 4 GiB); memfd |
| `DOK_WYNIK` | → klient | obiekt, a = rodzaj prośby, b = wynik (0, `K1_MAG_*`, `K1_DOK_BLAD_*` od −20 do −29), c = numer nowego wpisu (`DOK_NOWY`, `DOK_KONIEC`), d = jego typ, gdy to plik |
| `DOK_ZMIANA` | → klient | pliki się zmieniły — do każdego klienta z prawem listy (odświeżają widok) |
| `DOK_OTWORZ` | Pliki, pulpit → | obiekt = plik, a = aplikacja (nie Pliki), która otwiera jego typ → `DOK_WYNIK` |
| `DOK_WYBIERZ` | aplikacja, pulpit → | a = typ (0: każdy), b = rodzina, c = strefa, dla której jest plik (tylko pulpit), d = długość nazwy, pod którą program strefy chce zapisać (+ memfd z nią; a = b = 0) — okno wyboru pliku; odpowiedź później: `DOK_WYBRANY` (błąd od razu: `DOK_WYNIK`) |
| `DOK_WYBRANO` | Wybór pliku → | obiekt = wybrany plik (0: anulowano) → `DOK_WYNIK`; przy zapisie: obiekt = folder, a = długość nazwy (+ memfd z nią), b = 1 użytkownik zgodził się zastąpić plik o tej nazwie (`K1_DOK_BLAD_ZAJETA`, gdy jest zajęta, a b = 0) — skarbiec mówi nadzorcy `SKARB_ZAPIS_STREFY` albo, gdy plik ma być zastąpiony, `SKARB_DO_STREFY` |
| `DOK_WYBRANY` | → aplikacja | obiekt = plik, którego może teraz używać (0: anulowano) |
| `DOK_PROSBA` | → Wybór pliku | a = aplikacja, która prosi (0: program strefy d), b = typ (0: każdy), c = rodzina, d = strefa; same zera: nikt już nie czeka na wybór (okno zostało po poprzedniej prośbie) — okno się zamyka |
| `SKARB_URUCHOM` | → nadzorca | kanał sterujący: obiekt = plik (0: bez), a = aplikacja do uruchomienia (z plikiem: jej fd 5) |
| `SKARB_MIEJSCE` | → klient | miejsce na pliki (wyżej): a = zajęte MiB, b = na pliki MiB, c = wpisy, d = MiB pendrive'a za K1-DANE, e = 1 pliki są w pamięci — bez K1-DANE |
| `SKARB_PODZIAL` | Ustawienia → | co zajmuje miejsce na pliki: → `SKARB_CZESC` dla każdej części, potem `SKARB_WYNIK` |
| `SKARB_CZESC` | → Ustawienia | jedna część: obiekt = część 1…`K1_CZESCI_MAKS` (foldery stałe, Kosz, rezerwa), a = KiB, b = pliki (rezerwa: 0); bez nazw |
| `SKARB_POWIEKSZ` | Ustawienia → | „Użyj całego pendrive'a na dane” (gest użytkownika) → `SKARB_WYNIK` + `SKARB_MIEJSCE` |
| `POWIEKSZ_DANE` | → nadzorca | kanał sterujący: powiększ K1-DANE do końca pendrive'a (magazyn otwarty, prośba z Ustawień) |
| `POWIEKSZONO` | nadzorca → | kanał sterujący: a = 0 albo `K1_SKARB_ARG` / `K1_SKARB_IO` |
| `SKARB_WYCZYSC` | nadzorca → | kanał sterujący: a = właściciel — profil strefy; każdy kawałek dysku tej strefy usunięty („Wyczyść dane sesji”) |
| `SKARB_WYCZYSZCZONO` | → nadzorca | kanał sterujący: a = ten właściciel, b = 0 albo `K1_MAG_*`, c = usunięte kawałki |
| `SKARB_ZWOLNIJ` | nadzorca → | kanał sterujący, pola zerowe: Instalator instaluje od nowa na dysku tej K1-DANE (użytkownik wpisał „USUŃ”; także od nowa w miejscu K1 obok innego systemu i „Usuń K1 z tego dysku”) — magazyn zamknięty bez zapisu (klucz wymazany), partycja oddana, od teraz obiekty tylko w pamięci (do wyłączenia komputera) |
| `SKARB_ZWOLNIONO` | → nadzorca | kanał sterujący, pola zerowe: partycja zamknięta |
| `ZEGAR_PRZESUNIETY` | nadzorca → | kanał sterujący: a, b = o ile sekund nadzorca przestawił zegar z internetu (ze znakiem, 64 bity, najwyżej ±200 lat). Skarbiec: najpóźniejszy widziany zegar = teraz (także gdy zegar cofnięto), a czas każdego pliku w Koszu przesuwa się o tyle, o ile przesunął się czas zapisywany we wpisach (`dok_zegar_przesuniety`) — plik leżący w Koszu 2 dni ma dalej 28 dni, także gdy zegar skoczył z 2000 r. na dziś |

## Stan magazynu dla TPM (`epoka.c`, ADR 0057)
Nadzorca pamięta w TPM 2.0, jak daleko doszedł magazyn, i tak widzi dysk cofnięty do starszej kopii. Skarbiec wysyła mu
`SKARB_EPOKA`: identyfikator magazynu i generację nagłówka, która jest już na dysku — raz po otwarciu i raz po pierwszym
zapisie sesji. Nic z tego w logu.

## Format na dysku (bloki po 4096 B, liczby little-endian)
Formatowanie tylko wtedy, gdy pierwszy MiB partycji to zera; inaczej „obce dane — nie nadpisuję”. Magazyn formatu 1 (K1 do
0.9.1) skarbiec rozpoznaje, ale go nie otwiera ani nie nadpisuje: dane są wtedy tylko w pamięci.

| Miejsce | Zawartość |
|---|---|
| blok 0 i 1 | nagłówek w dwóch kopiach (generacja parzysta i nieparzysta) |
| bloki 2… | N odcinków po S bloków: S = 257 × 2, 4 … 64 (miejsce na tyle kawałków 1 MiB), co najmniej 16 odcinków, gdy partycja pozwala (bardzo mała partycja — S 64–256); reszta partycji za ostatnim odcinkiem nieużywana |

Nagłówek: `K1SKARB1`, wersja 2, flagi, uuid, generacja, liczba bloków (2 + N·S), S, Argon2id (KiB, przejścia), N,
licznik generacji odcinków, bloki i wpisy spisu, sól, owinięty klucz główny, długość ogona (1–128), zero, ogon (po
16 B: odcinek, ile bloków zapisano, generacja; generacje rosną), zera do bajtu 4080, MAC. Pierwszy odcinek ogona
zaczyna się spisem; ostatni to **głowa** — tam idą nowe rekordy.

Rekord (wielokrotność bloku): liczba bloków (u32), 0 (u32), nonce (24) i MAC (16) metryczki, **metryczka**
(48 B szyfrogramu: typ — obiekt / usunięcie / spis, 0, właściciel, długość, czas, nazwa 32), nonce (24) i MAC (16)
treści, **treść** (szyfrogram), zera do końca bloku. Dane dodatkowe metryczki: uuid, odcinek, jego generacja,
pozycja, liczba bloków; treści: MAC metryczki. Rekord z kawałkiem 1 MiB ma 257 bloków.

Spis: rekordy typu „spis” (kawałki do 1 MiB) — numer kawałka, liczba wpisów, N spisu (odcinki w chwili zapisu; po
powiększeniu nagłówek ma więcej — dopisane odcinki są wolne), 0; w kawałku 0 generacja każdego z N odcinków
(0 — bez żywych obiektów); wpis: właściciel (u16), długość nazwy (u8), 0, odcinek, pozycja, długość, nazwa.
Otwarcie: nagłówek → spis (każdy wpis sprawdzony: odcinek w użyciu, nie odcinek spisu, rekord mieści się w odcinku,
nazwa bez zer, bez powtórzeń) → metryczki rekordów ogona po kolei (odcinek ogona, który po spisie został głową,
nie może już mieć obiektów ze spisu). Treść — dopiero przy odczycie obiektu.

Zapis: rekord do głowy → `fdatasync` → nagłówek → `fdatasync`; pełna głowa → wolny odcinek (bez żywych obiektów, spoza
ogona) dostaje nową generację i zostaje głową (czasem z nowym spisem — wtedy ogon zaczyna się od niego). Zapas: 3 %
odcinków, co najmniej 2; zapis danych zawsze zostawia jeden wolny. Kompaktowanie: odcinek spoza ogona z najmniejszą
ilością żywych danych — jego obiekty do głowy, po kilka MiB na krok (`k1_mag_kompaktuj_krok`). Do 262 144 obiektów.

### Porządkowanie w przerwach (`przerwy.c`)
Miejsce po starych wersjach obiektów odzyskuje **kompaktowanie**: żywe obiekty najmniej zajętego odcinka przechodzą do głowy.
Krok to najwyżej 4 MiB, po 0,5 s bez próśb, gdy wolnych odcinków jest mało; gdy bardzo mało — także między prośbami, żeby
żaden zapis nie musiał sam porządkować odcinka. Najdłuższa przerwa w odpowiedziach trafia do logu, a prośba dłuższa niż 1 s —
osobno. Błąd kroku wstrzymuje porządkowanie do końca sesji.

### Czas otwarcia
Otwarcie czyta spis i metryczki ogona, nie treść: 4 GiB plików to 0,4 MiB odczytu (`testy/host/pomiar_magazynu.c`). Ekran po
1,5 s rusza z ustawieniami domyślnymi i stosuje zapisane, gdy przyjdzie odpowiedź.

## Obsługa błędów
Brak partycji, dwie partycje „K1-DANE” bez znanego dysku startu, obce dane, uszkodzony magazyn → dane tylko w pamięci, partycja
nietknięta, wpis w logu. Awaria skarbca → nadzorca uruchamia go ponownie i daje klientom nowe kanały.

## Powierzchnia ataku
Parser nagłówka, rekordów, spisu i ogona (fuzzing także z poprawnym MAC — bez hasła napastnik zna klucz), wpisy plików z dysku,
nazwy i komunikaty od klientów, memfd (pieczęcie i rozmiar sprawdzane), tabela praw.

## Testy
| Test | Co sprawdza |
|---|---|
| `test_odcinki`, `test_odcinki_pelny` (host) | format: **przerwa prądu po każdym zapisie**, także w środku paczki; zmienione bajty, kłamiące nagłówki z dobrym MAC, stary odcinek podłożony ponownie, pełny magazyn, powiększenie, 70 000 obiektów, magazyn formatu 1 nietknięty |
| `test_indeks`, `test_skarb_zalegle` (host) | indeks; kolejka odpowiedzi na prawdziwym kanale |
| `test_dokumenty`, `test_notatki` (host) | pliki przez prawdziwy kanał: nazwy, typy, zapis kawałkami i jego przerwanie, naprawa wpisów, Kosz przy złym zegarze, limity i rezerwa, prawa każdego klienta (NEGATYWNE), podział miejsca |
| `test_komunikat` (host) | pola każdego komunikatu |
| `fuzz_magazyn`, `fuzz_dokument` | surowy obraz, ciągi operacji z ponownym otwarciem; lista wpisów i nazwy |
| `t_klatki`, `t_proby`, `t_skarb_zalegle`, `t_skarb_strefy` (w systemie) | klatka i próby w niej; klient, który przestaje odbierać; sesja nie widzi dysku innej, aplikacja nie nazwie dysku ani obrazu (NEGATYWNE) |
| `test-skarbiec.sh` (QEMU) | magazyn formatu 1, 20 000 wersji jednego obiektu, pełna K1-DANE, „Użyj całego pendrive'a” z przerwaniem i dokończeniem |
| `test-m4.sh`, `test-m5.sh`, `test-pliki.sh`, `test-pendrive.sh` (QEMU) | dane wracają po ponownym starcie; na dysku brak jawnego tekstu; obraz USB; pendrive podłączony po starcie |
