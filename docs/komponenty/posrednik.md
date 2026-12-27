# Komponent: posrednik (pośrednik grafiki — szybka grafika strefy przez most „native context”)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE: karty Intela (i915) i AMD (amdgpu). PRZETESTOWANE na hoście (`test_rodziny_kart` — cały pośrednik z udawaną kartą każdej rodziny, `test_posrednik`, `test_posrednik_i915`, `test_posrednik_amdgpu`, `test_plot`, `test_karty`, fuzzing), w systemie (`t_posrednik`) i z wnętrza strefy próbnej (`test-strefa.sh`, tryby 16 i 17) — z silnikiem testowym, bo QEMU nie udaje karty Intela ani Radeona. Prawdziwą kartę sprawdza właściciel (IdeaPad, Zephyrus) |
| **Przewodnik po całości** | [`szybka-grafika.md`](szybka-grafika.md) — od Firefoksa w strefie do płaszczyzny ekranu |
| **Decyzje** | ADR 0049 (most native context), 0079 (karty AMD), 0080 (która karta), 0088 (mapowania, płoty), 0093 (filmy na Radeonie), 0097 (lista wywołań karty), 0126 (rodziny kart), 0130 (Radeony GCN 1 i 2) |

| Plik | Co robi |
|---|---|
| `src/posrednik/main.c` | kanał i okno strumienia |
| `prosby.c` | strumień próśb: kopia, sprawdzenie, wykonanie, odpowiedzi, odmowy — ten sam dla każdej karty |
| `zasoby.c` | co strefa trzyma na karcie: pamięć wspólna, bufory dla VMM-a, koniec programu strefy |
| `rodziny.c` | tabela rodzin kart z mostem (`K1_RODZINY_KART`) |
| `i915.c`; `amdgpu.c`, `amdgpu_cs.c` | rodzina karty: czy karta oddziela strefy, wykonanie jej próśb |
| `plot.c` | kiedy karta skończyła paczkę; zawieszenie |
| `wysylka.c` | kolejka do klienta |
| `karta.c` | wywołania karty; która to rodzina |
| `praca.c` | ile pracy poszło do karty, według jej silnika |
| `testowy.c` | silnik testowy — bez karty |
| `src/wspolne/k1_posrednik.{h,c}` | wspólne: nagłówek prośby, tabela buforów, limity (czyste) |
| `src/wspolne/k1_posr_i915.{h,c}`, `k1_posr_amdgpu.{h,c}` | formaty próśb rodziny i sprawdzanie pole po polu (czyste) |
| `src/wspolne/k1_rodziny_kart.{h,c}`, `k1_karty.{h,c}` | tabela rodzin kart; reguła wyboru karty |
| `src/nadzorca/posrednik.c`, `karta.c`, `ioctle_karty.h` | pytanie przy starcie, pośrednik strefy, węzeł karty, klatka |

## Cel
Przeglądarka i aplikacje w strefie rysują kartą graficzną laptopa, a strefa nie dotyka karty. W strefie działa prawdziwy
sterownik (Mesa) i sam przygotowuje pracę; przez most do K1 idą tylko proste prośby: utwórz bufor, udostępnij go, wykonaj
paczkę pracy, powiedz, kiedy skończona. Mały proces w klatce sprawdza każdą prośbę pole po polu i dopiero wtedy przekazuje
ją karcie. Dlaczego tak, a nie poleceniami rysowania (virgl, Venus) albo oddaniem karty strefie (VFIO) — `szybka-grafika.md`.

## Granica zaufania
Klient (VMM strefy — w nim działa obcy kod przeglądarki i sterownika karty gościa) jest wrogi. Pośrednik:
- przyjmuje komunikaty tylko od UID swojego klienta (VMM swojej strefy; nadzorca i program testowy — UID 0);
- strumień próśb z okna najpierw **kopiuje** do własnej pamięci, dopiero potem go sprawdza (klient może zmieniać okno
  w każdej chwili); do pamięci wspólnej mostu tylko pisze (odpowiedź buduje u siebie i przepisuje co najwyżej tyle
  bajtów, ile gość tam przewidział);
- sprawdza każdą prośbę (`k1_posr_sprawdz`): nagłówek (długość, wyrównanie, miejsce odpowiedzi), rodzaj z tabeli
  rodziny (`K1_POSR_I915_PROSBY`, `K1_POSR_AMD_PROSBY`), każde pole w zakresie, a **żadnego wskaźnika gościa nie używa** — każdy wskaźnik, który czyta
  jądro, buduje sam z pól, które przeszły sprawdzenie (łańcuchy rozszerzeń od nowa, numery zasobów gościa → uchwyty
  karty, a uchwyty nigdy nie wracają do gościa);
- przepuszcza **mniej niż virglrenderer** (wzór, nie biblioteka — T11): bez relokacji (iris używa tylko przypiętych
  adresów), bez płotów gościa (`FENCE_IN`, `FENCE_ARRAY`, `USE_EXTENSIONS` — wskaźniki), bez `SECURE`, bez parametrów
  kontekstu spoza listy (`SSEU`, `PROTECTED_CONTENT` do ustawienia…), bez kontekstu, którego nie da się zablokować
  (`BANNABLE` = 1), bez rozszerzenia bufora `PROTECTED_CONTENT` (`SET_PAT` — tak, tylko po „regionach” i z indeksem ≤ 4:
  Mesa dodaje je na Meteor / Arrow Lake), bez zapytań o liczniki
  wydajności (`PERF_CONFIG`), tylko jeden rejestr do odczytu (zegar karty — jak lista jądra);
- liczy pamięć buforów strefy i odmawia, zanim zapyta kartę (T14).

Kartę od pracy innych stref i ekranu K1 oddziela sama karta: każdy klient węzła render ma własną przestrzeń adresów
karty (pełne PPGTT) i własne rejestry kontekstu. Na karcie bez tego pośrednik nie startuje (`K1_POSR_NIE_*`) — X230
(Ivy Bridge, tylko „aliasing PPGTT”) szybkiej grafiki nie ma (ADR 0049 pkt 7, D8). Sterownik karty w jądrze K1 jest mimo
to w zasięgu sprawdzonych próśb strefy — to ryzyko (RYZYKA R100, R128), dlatego sesje Bank i Prywatna mają przełącznik
domyślnie wyłączony.

Jeden pośrednik na strefę (Bank nie dzieli go z Ogólną), każdy z własnym UID i cgroup. Awaria pośrednika albo
zawieszenie karty przez kontekst strefy kończy **szybką grafikę tej strefy** — K1, ekran i inne strefy żyją; restartu
nie ma (do następnego otwarcia sesji — T15).

## Uprawnienia
| Proces | UID | cgroup i limity | Deskryptory |
|---|---|---|---|
| pytanie przy starcie (wiersz `POSREDNIK`) | 110 | `posrednik`: 768 MiB (`K1_POSR_PAMIEC`) + 128 MiB (`K1_POSR_ZAPAS`), 1 proces, `RLIMIT_FSIZE` 0, 4096 deskryptorów | 3 — kanał do nadzorcy, 4 — węzeł render karty |
| pośrednik strefy *nr* | 500 + *nr* | `posrednik-<nr>`: limit pamięci karty strefy (`k1_posr_pamiec`: ćwierć pamięci komputera, 768 MiB–4 GiB) + 128 MiB, reszta jak wyżej | 3 — kanał do klienta, 4 — węzeł render (silnik testowy: jego „pamięć karty”), amdgpu: 5–20 — ten sam węzeł jeszcze raz dla każdego z 16 kontekstów gościa; potem okno, pamięć wspólna, płoty |

Oba: brak ścieżek (Landlock), 0 capabilities, seccomp z samą bazą i numerami `ioctl` **rodziny swojej karty**
(i915: 21, amdgpu: 15, silnik testowy: 3 wspólne; `klatka_posrednika`, listy w `src/nadzorca/ioctle_karty.h` — porównują je
z kodem `scripts/sprawdz-karty.py` i `scripts/sprawdz-ioctle.py`). Pośrednik nie ma `open`, `memfd_create` ani `socket`: okno i pamięć wspólną daje mu klient,
bufor dla VMM-a to dma-buf z karty (`PRIME_HANDLE_TO_FD`).

Węzeł render otwiera tylko nadzorca (`karta.c`) i daje go wyłącznie dekoderowi filmów i pośrednikowi (karty według
`K1_RODZINY_KART`) — nigdy ekranowi, aplikacji ani VMM-owi (`AGENTS.md` §4 p. 7).

## Prośby mostu i915 (`K1_POSR_I915_PROSBY`, `k1_posr_i915.h`)
Układ każdej prośby jest bajt w bajt ten z virglrenderera 1.3.0 (jego pliki i915_proto.h i drm_hw.h, katalog drm), bo
pisze je Mesa w strefie; `_Static_assert` pilnuje rozmiarów i przesunięć, a `src/posrednik/i915.c` — zgodności
z układami jądra (`i915_drm.h`).

| Prośba | Co robi | Co K1 sprawdza (poza nagłówkiem) | Odpowiedź |
|---|---|---|---|
| `IOCTL` | jeden z prostych ioctl z tabeli `K1_POSR_I915_IOCTLE` | numer z tabeli, długość argumentu = jego rozmiar; pola: zegar karty (jedyny rejestr), tiling ≤ Y, domeny CPU/GTT/WC, `flags` i `pad` struktur jądra = 0 (`pad` prośby mostu — nieczytany, niżej), parametry kontekstu z listy (rozmiar 0, priorytet −1023…0), przestrzeń adresów bez rozszerzeń; numer zasobu gościa → uchwyt karty | `ret` (+ argument, gdy jądro go zapisuje) |
| `GETPARAM` | parametr karty | numer 1…59 | `ret`, wartość (wersja mapowania GTT ≥ 5 → 4, jak virglrenderer) |
| `QUERY` | zapytanie o kartę (topologia, silniki, regiony pamięci…) | rodzaj z listy (bez liczników wydajności), `flags` = 0 (podplastry: silnik rysowania), ≤ 64 KiB | `ret`, długość, dane |
| `GEM_CREATE` | bufor nazwany numerem blob gościa | rozmiar 1 B…512 MiB, blob ≥ 1, pamięć strefy (T14) | — |
| `GEM_CREATE_EXT` | to samo z regionami pamięci | jak wyżej + jedno rozszerzenie „regiony” (1…4, system albo urządzenie), po nim najwyżej „PAT” (indeks 0…4, zarezerwowane = 0; Meteor / Arrow Lake) | — |
| `KONTEKST` | kontekst karty z parametrami | do 8 parametrów z listy (priorytet, przechwytywanie błędów, `BANNABLE` = 1, odzyskiwalny, przestrzeń adresów, trwałość, silniki 1…8 znanych klas), `ctx_id` = 0, ≤ 64 kontekstów strefy | `ret`, numer kontekstu |
| `EXECBUFFER` | paczka pracy | flagi z listy (silnik, `NO_RELOC`, `HANDLE_LUT`, `BATCH_FIRST`), 1…4096 buforów bez relokacji, flagi bufora z listy (bez `PAD_TO_SIZE`), `rsvd` = 0, wyrównanie potęgą 2; płot wyjścia prosi K1 | `ret` |
| `MMAP_MODE` | jak gość mapuje bufor | tryb GTT…FIXED | — |
| `BUSY` | czy karta pracuje na buforze | zasób | `ret`, zajęty |

Strumień idzie prośba po prośbie. **Odmowa — jądra albo K1 — wraca do gościa jak odmowa jądra** (i915: `ret` = errno,
amdgpu: wartość ujemna), a strumień idzie dalej: Mesa czeka na każdą prośbę z odpowiedzią, więc cisza zawiesiłaby program.
`POSR_WYNIK` b mówi, co odrzuciło K1 (`K1_POSR_BLAD_*`), c — ile zrobiono; log podaje numer polecenia. Zatrzymuje strumień
tylko zły nagłówek (nie wiadomo, gdzie zaczyna się następna prośba). Po każdej prośbie pośrednik wpisuje jej numer
(`seqno`) do pamięci wspólnej.

**Pola `pad`** struktur samego mostu (`K1_POSR_PAD`) nie są czytane: Mesa ich nie ustawia, a virglrenderer też ich nie
czyta. Pola struktur jądra w prośbie muszą być zerem.

## Bufory
- Gość tworzy bufor (`GEM_CREATE`) pod numerem blob; gdy w strefie powstaje z niego zasób virtio-gpu, VMM mówi `POSR_BLOB`
  (zasób, blob, rozmiar — musi się zgadzać) i od tej chwili prośby wskazują bufor numerem zasobu.
- `POSR_BUFOR` daje VMM-owi bufor jako dma-buf i sposób mapowania (`K1_POSR_MAPA_*`). VMM mapuje go gościowi — **nigdy
  wykonywalnie** (niezmiennik 1) — albo podaje ekranowi K1, gdy strefa pokazuje go jako swój obraz.
- `POSR_ZWOLNIJ`: zasób odchodzi, uchwyt karty też.
- **Limit**: wszystkie bufory strefy razem najwyżej limit pamięci karty strefy, liczone przed utworzeniem
  (`K1_POSR_BLAD_PAMIEC` — gość dostaje błąd, Firefox wraca do rysowania procesorem). Bufory bez numeru zasobu: do 512.
- Pamięć buforów liczy się do cgroup tego, kto je wypełnia: pośrednika albo VMM-a. Rozdzielacz pamięci dolicza ją do
  strefy, a przy braku pamięci jądro zabija pośrednika strefy przed usługą K1.

## Płoty i zawieszenie
- Każda paczka pracy daje płot wyjścia (sync_file); pośrednik trzyma ostatni na każdej osi (1 + silnik paczki). `POSR_PLOT`
  albo płot sklejony z `POSR_PROSBY` dostaje `POSR_PLOT_GOTOWY`, gdy ostatnia paczka tej osi się skończy.
- Odpowiedzi jednej osi idą **w kolejności pytań**: jądro gościa bierze odpowiedź za wszystkie wcześniejsze płoty tej osi.
  Ponad 256 pytań naraz pośrednik czeka na najstarszy płot.
- amdgpu: płot to syncobj pliku kontekstu gościa — jeden na oś, zrobiony przy pierwszej paczce (ADR 0088). Gdy nie da się
  go wydać jako sync_file, pośrednik czeka na paczkę na miejscu.
- **Zawieszenie karty**: gdy płot się kończy, pośrednik pyta kartę, czy kontekst tej paczki był winny resetu (najwyżej raz na
  sekundę, przy błędzie od razu). Winny kontekst trafia do `banned_ctx_mask` pamięci wspólnej, pośrednik kończy się kodem 3
  (`K1_POSR_KONIEC_ZAWIESZENIE`), a nadzorca zapisuje „kontekst strefy zawiesił kartę — koniec szybkiej grafiki tej strefy”.
  i915 resetuje sam silnik; amdgpu potrafi zresetować całą kartę (RYZYKA R128).

## Kanał do klienta (`wysylka.c`)
Nic nie ginie: komunikat, którego gniazdo nie przyjęło, czeka w kolejce (1024 miejsca, po kolei, z kopią deskryptora)
i idzie przy `POLLOUT`; pełna kolejka — pośrednik czeka na klienta. Zgubiony `POSR_PLOT_GOTOWY` zostawiłby Mesę czekającą bez
końca. VMM przy pełnym gnieździe też czeka (do 10 s) i w tym czasie czyta odpowiedzi. Słowa pamięci wspólnej, które gość czyta
w trakcie (`seqno`, `banned_ctx_mask`, `async_error`), pośrednik pisze jednym zapisem atomowym, po odpowiedzi.

## Przebieg
**Pytanie przy starcie** (`src/nadzorca/posrednik.c`): kilka sekund po pulpicie, po dekoderze filmów, nadzorca uruchamia
pośrednika bez strefy. Ten sprawdza kartę (i915: pełne PPGTT, izolacja kontekstów, przypięte adresy, płoty wyjścia; amdgpu:
wersja 3.40, `ACCEL_WORKING`, `DEV_INFO`), odpowiada `POSR_UMIE` i kończy. Wynik idzie do Ustawień (`POSR_KARTA`). Sesja
otwierana przed odpowiedzią czeka na nią do 10 s (pytanie idzie wtedy od razu), potem otwiera się bez szybkiej grafiki.

**Pośrednik strefy** rusza razem z VMM-em sesji, która ma włączony przełącznik, i kończy się z nim. Awaria albo zawieszenie
kończy szybką grafikę tej strefy do następnego otwarcia sesji.

**Konteksty gościa**: każdy proces strefy, który otworzy kartę, to osobny kontekst (1…16). Ma swoją pamięć wspólną
(`POSR_WSPOLNA`), numery blobów i osie płotów; `POSR_GOSC_KONIEC` niszczy jego konteksty karty, bufory bez numeru zasobu
i płoty (czekające — od razu „gotowe”). Zasoby należą do strefy i zostają do `POSR_ZWOLNIJ`.

1. Pośrednik → klient: `POSR_UMIE` (czy karta oddziela strefy; numer karty i wersja sterownika — VMM poda je gościowi
   w zbiorze możliwości DRM virtio-gpu). Karta, która nie oddziela — pośrednik kończy się zaraz po nim.
2. Klient → pośrednik: `POSR_OKNO` + memfd dokładnie `K1_POSR_OKNO` (4 MiB) i dla każdego kontekstu gościa
   `POSR_WSPOLNA` + memfd pamięci wspólnej mostu (jego blob 0, 4 KiB…1 MiB) — wszystkie z pieczęciami „bez zmniejszania
   i powiększania”.
3. `POSR_PROSBY` (kontekst gościa, długość strumienia i jego miejsce w oknie; opcjonalnie sklejony płot w `b, c, d`) → `POSR_WYNIK` (c = ile zrobiono; następne prośby klient może wysłać przed wynikiem, wyniki idą po kolei) i przy sklejonym płocie `POSR_PLOT_GOTOWY` po jego zakończeniu; odpowiedzi w pamięci wspólnej tego kontekstu.
4. `POSR_BLOB`, `POSR_BUFOR` (→ `POSR_DMABUF` + dma-buf), `POSR_ZWOLNIJ`, `POSR_PLOT` (→ `POSR_PLOT_GOTOWY`),
   `POSR_GOSC_KONIEC`.
Komunikat, który nie przejdzie sprawdzenia, jest odrzucany bez odpowiedzi (liczony w logu, najwyżej linia na 100).

## Komunikaty
| Typ | Kierunek | Pola |
|---|---|---|
| `POSR_OKNO` | klient → posrednik | wszystko 0; + memfd okna |
| `POSR_WSPOLNA` | klient → posrednik | obiekt = kontekst gościa 1…16, a = rozmiar 4096…1 MiB (wielokrotność 4096); + memfd pamięci wspólnej |
| `POSR_PROSBY` | klient → posrednik | obiekt = kontekst gościa, a = długość strumienia 16 B…1 MiB (wielokrotność 4), b = 0 (bez płotu, c = d = 0) albo 1 + oś płotu (1…65) z c, d = numer płotu (sklejony płot — rejestrowany zaraz po `POSR_WYNIK`), e = początek strumienia w oknie (wielokrotność 8, e + a ≤ 4 MiB) |
| `POSR_BLOB` | klient → posrednik | obiekt = zasób 1…16383, a = blob ≥ 1 (numer kontekstu gościa d), b, c = rozmiar 1 B…512 MiB, d = kontekst gościa |
| `POSR_BUFOR` | klient → posrednik | obiekt = zasób |
| `POSR_ZWOLNIJ` | klient → posrednik | obiekt = zasób |
| `POSR_PLOT` | klient → posrednik | obiekt = oś 0…64, a, b = numer płotu, c = kontekst gościa (jego osie) |
| `POSR_GOSC_KONIEC` | klient → posrednik | obiekt = kontekst gościa, reszta 0 — proces strefy zamknął kartę (odpowiedź `POSR_WYNIK`) |
| `POSR_UMIE` | posrednik → klient | a = `K1_POSR_KARTA_BRAK`/`NIE`/`UMIE`, b = powód (`K1_POSR_NIE_*`, tylko NIE) albo rodzina karty (numer wiersza `K1_RODZINY_KART` z mostem, tylko UMIE), c = numer karty PCI, d = rewizja, e = wersja sterownika (c–e tylko UMIE) |
| `POSR_CECHY` | posrednik → klient | liczby, których Mesa strefy potrzebuje od rodziny karty, zaraz po `POSR_UMIE`, gdy rodzina je ma: obiekt = rodzina, a–e = jej liczby (amdgpu: a = `address32_hi`, górne 32 bity adresów 32-bitowych karty; reszta 0) |
| `POSR_WYNIK` | posrednik → klient | obiekt = zasób albo 0, a = typ prośby, b = 0 albo `K1_POSR_BLAD_*`, c = ile próśb zrobiono (`POSR_PROSBY`), d = ile zgłoszeń rysowania (bez filmów) trafiło do karty, e = ile zgłoszeń filmów (VCN) — d i e tylko dla `POSR_PROSBY`, inaczej 0; VMM sumuje je dla Zasobów (`STREFA_KARTA`) |
| `POSR_DMABUF` | posrednik → klient | obiekt = zasób, a = `K1_POSR_MAPA_*`, b, c = rozmiar; + dma-buf |
| `POSR_PLOT_GOTOWY` | posrednik → klient | obiekt = oś, a, b = numer płotu, c = kontekst gościa |
| `POSR_KARTA` | nadzorca → Ustawienia (fd 4) | a = `K1_POSR_KARTA_*` (też `SPRAWDZA`, `BLAD`), b = kod (NIE: powód; BLAD: kod wyjścia albo 128 + sygnał) |
| `TEST_POSREDNIK` | program testowy → nadzorca | a = strefa, b = 0 karta / 1 silnik testowy → `TEST_GNIAZDO` + kanał klienta |

## Karty AMD (ADR 0079)
**Rodziny kart — jedna tabela.** `K1_RODZINY_KART` (`k1_karty.h`): rodzina, sterownik w sysfs, siła. `struct rodzina`
(`posrednik.h`) mówi, co jest inne: nagłówek pamięci wspólnej (i915 16 B, amdgpu 88 B), sprawdzenie i wykonanie próśb, koniec
kontekstu gościa, zwolnienie zasobu, winny kontekst. Okno, tabela buforów, dma-bufy i płoty są wspólne.

**Która karta** (`k1_karta_grafiki`): karta ekranu, potem silniejsza rodzina, więcej własnej pamięci, niższy numer.

**Tylko od GCN 3.** Karty rodzin sprzed `AMDGPU_FAMILY_VI` (GCN 1 i 2, ADR 0130) dostają `K1_POSR_NIE_MOST`: formatu ich paczek pracy pośrednik nie
sprawdza. Pulpit działa na nich zwykle, a Ustawienia mówią, że szybkiej grafiki na tej karcie nie ma.

**Izolacja.** amdgpu daje każdemu otwarciu węzła render osobną przestrzeń adresów karty, a radeonsi sam wybiera adresy
buforów — więc pośrednik dostaje węzeł 17 razy: fd 4 (plik domowy) i fd 5–20, po jednym na kontekst gościa. Bufor powstaje
i zostaje w pliku kontekstu, który go utworzył (`o->gdzie`), bez eksportu i importu; do pliku domowego przechodzi dopiero,
gdy użyje go inny kontekst albo twórca zamknie kartę. Bez tych plików — `K1_POSR_NIE_PLIKI`.

**Prośby (`k1_posr_amdgpu.h`, układ bajt w bajt z virglrenderera 1.3.0 `amdgpu_virtio_proto.h` = Mesa 26.2.6):**

| Prośba | Co robi | Co K1 sprawdza (poza nagłówkiem) | Odpowiedź |
|---|---|---|---|
| `QUERY_INFO` | zapytanie o kartę | rodzaj z listy `K1_POSR_AMD_ZAPYTANIA` (20), argumenty zapytania (rejestry: 1…128, długość = 4 × liczba), odpowiedź 1 B…64 KiB | `ret`, dane |
| `GEM_NEW` | bufor nazwany numerem blob | rozmiar 1 B…512 MiB, wyrównanie potęgą 2 do 1 GiB, domeny GTT/VRAM (albo sama OA ≤ 16 B), flagi z białej listy — bez `VM_ALWAYS_VALID`, `ENCRYPTED`, `CP_MQD`, `PREEMPTIBLE`, `COHERENT`, `UNCACHED`; pamięć strefy | — (błąd: `async_error` + 1) |
| `BO_VA_OP` | mapowanie bufora w przestrzeni adresów kontekstu gościa | operacja 1…4, flagi z listy, adres, przesunięcie, długość w stronach 4 KiB; zakres rzadki (PRT) tylko bez zasobu; bufor już zwolniony przez strefę — `−EINVAL` bez `async_error`, tak samo nieudane odmapowanie (`UNMAP`, `CLEAR`) — nic tam nie było | `ret` |
| `CS_SUBMIT` | paczka pracy | kontekst tego kontekstu gościa, oś 1…64, do 128 kawałków w granicach prośby: IB (32 B, do 16; GFX, obliczenia, SDMA, silniki wideo `VCN_DEC` i `VCN_ENC` — ADR 0093; instancja 0), lista buforów (jedna, do 4096 — także pusta; priorytet ≤ 32), płot użytkownika (zasób), zależności (wielokrotność 24 B, razem do 64); co najmniej jeden IB; kawałki składa pośrednik, płot wyjścia (syncobj → sync_file) — on sam | `ret` |
| `SET_METADATA` | metadane bufora (tiling) | zasób, metadane do 256 B (wielokrotność 4) | `ret` |
| `BO_QUERY_INFO` | o buforze | zasób | `ret`, 312 B (rozmiar, domeny, flagi, metadane) |
| `CREATE_CTX` | kontekst karty albo jego koniec | priorytet −1023…0; koniec — tylko kontekst tego kontekstu gościa | `ret`, numer kontekstu |

Kolejki użytkownika (prośby 8–10, `AMD_USERQ`) — odmowa. Odmowa jądra wraca w `ret` i trafia do logu (same liczby). Przy
prośbach bez odpowiedzi rośnie `async_error`: radeonsi traktuje kontekst jak utracony i robi nowy, a log mówi „gość G: <co> —
błąd E, strefa widzi reset karty” (dziesięć pierwszych, potem co setny). Zawieszenie: `CS` z `ECANCELED` i stan kontekstu
„winny” (`AMDGPU_CTX_OP_QUERY_STATE2`). VMM podaje gościowi capset 592 B z `context_type` 2 (`czesc_AMDGPU`).

## Silnik testowy
QEMU nie udaje karty Intela ani Radeona, więc całą drogę poza samą kartą testuje `testowy.c`: odpowiada jak karta Skylake, która
oddziela strefy; „pamięć karty” to rzadki memfd od nadzorcy (512 MiB, na fd 4), który VMM strefy próbnej mapuje jak dma-buf.
Paczka o długości `K1_POSR_TEST_ZAWIESZENIE` „zawiesza kartę”. Nadzorca wybiera go tylko na prośbę programu testowego
(`TEST_POSREDNIK` b = 1, strefa próbna w trybach 16 i 17) — nigdy dla prawdziwej sesji.

## Praca karty w logu (`praca.c`)
Pośrednik liczy zgłoszenia do karty według jej silnika (grafika, obliczenia, kopiowanie, filmy; amdgpu — po `ip_type`
każdego IB). Póki strefa coś zleca, co 10 s wiersz `praca karty w ostatnich N s (zgłoszeń): …`, na końcu `praca karty razem
(zgłoszeń): …`. Po tym na sprzęcie widać, czy karta naprawdę rysuje strony i rozpakowuje filmy (`szybka-grafika.md`,
„Diagnostyka”). VMM mierzy drogę każdej prośby w wierszu `pomiar VMM`.

## Testy
| Test | Rodzaj |
|---|---|
| host `test_rodziny_kart`: kontrakt rodziny — prawdziwy kod pośrednika z udawaną kartą (`karta_falszywa.h`), ta sama droga dla każdej rodziny z mostem: kontekst, bufor, zasób, paczka pracy z płotem, bufor wspólny dwóch programów, odmowa jądra i K1, zawieszenie, koniec programu; na końcu na karcie nic nie zostaje; każde wywołanie jest na liście klatki tej rodziny | jednostkowy / negatywny |
| host `test_posrednik`: tabela buforów i limit pamięci strefy, komunikaty kanału | jednostkowy / negatywny |
| host `test_posrednik_i915`: każda prośba, jak pisze ją Mesa, przechodzi; każde pole poza listą (relokacje, płoty gościa, wskaźniki w rozszerzeniach, ioctl i parametry spoza listy, inny rejestr, zapytania o wydajność, `BANNABLE` 0, nieznane klasy silników), złe długości, odpowiedź, która się nie mieści — odmowa; „PAT” po „regionach” przyjęty, „PAT” bez nich, z indeksem ponad 4, z polami zarezerwowanymi albo ucięty — odmowa; odczyt `PROTECTED_CONTENT` kontekstu przyjęty, ustawienie — odmowa; każdy ucięty kawałek prośby odrzucony bez czytania poza nim; prośby ze śmieciami tam, gdzie Mesa ich nie ustawia (`pad` mostu, wartość `GETPARAM`), przechodzą; tabela buforów (blob, zasób, rozmiar, pamięć strefy, limit czekających); komunikaty `POSR_*`, `TEST_POSREDNIK` | jednostkowy / negatywny |
| `fuzz_posrednik_i915` (strumień próśb i915 + rozmiar miejsca na odpowiedzi) | fuzzing |
| host `test_plot`: płoty prawdziwego `plot.c` (płot = rura): odpowiedzi jednej osi w kolejności pytań, choć późniejsza paczka skończyła pierwsza; pytanie bez paczki czeka za poprzednimi; osie gości osobno; płot przeniesiony, nie skopiowany, zamknięty po odpowiedzi; zastąpiony płot zamknięty; koniec gościa odpowiada wszystkim; zawieszenie; 257 pytań przy 256 miejscach — czeka na najstarszy, nie kończy się | jednostkowy / negatywny |
| host `test_posrednik_amdgpu`: każda prośba amdgpu, jak pisze ją Mesa (radeonsi), przechodzi; zapytania spoza listy, flagi bufora spoza listy (`VM_ALWAYS_VALID`, `ENCRYPTED`), domena OA z inną, adresy poza stronami, PRT z buforem, kawałki paczki poza prośbą, nieznane kawałki, za dużo IB i zależności (razem), metadane za długie, priorytet ponad normalny, kolejki użytkownika (8–10), druga lista buforów, pół wpisu listy — odmowa; pusta lista buforów przyjęta; każdy ucięty kawałek prośby odrzucony; `address32_hi` jak libdrm | jednostkowy / negatywny |
| `fuzz_posrednik_amdgpu` (strumień próśb amdgpu + rozmiar miejsca na odpowiedzi) | fuzzing |
| host `test_karty`: karta szybkiej grafiki — Radeon przed kartą w procesorze i przed Intelem, nieznany sterownik nigdy | jednostkowy |
| w systemie `t_posrednik` (QEMU): bez karty Intela nadzorca nie daje pośrednika z kartą; silnik testowy strefy próbnej: `POSR_UMIE`, klatka (UID 501, cgroup `posrednik-1`, seccomp, tylko przekazane deskryptory), okno złej wielkości odrzucone, strumień trzech próśb z odpowiedziami w pamięci wspólnej, bufor → zasób, paczka pracy, płot; relokacje, ioctl spoza listy, płot gościa, wskaźnik w rozszerzeniu, ucięty strumień — odrzucone; nieznany zasób w paczce → `EINVAL` dla gościa; komunikaty poza zakresem — odrzucone, pośrednik żyje; odrzucona prośba gościa dostaje odmowę (`EINVAL`), nie ciszę; bufory ponad limit — odmowa; „zawieszenie karty” kończy pośrednika, kontekst zablokowany, ekran i nadzorca żyją | funkcjonalny / negatywny |
| w systemie `t_proby`: próby w klatkach `posrednik` i `posrednik-1`…`posrednik-5` | negatywny |
| `test-m4` (QEMU): Ustawienia → Przeglądarka — linia „nie obsługuje szybkiej grafiki” (stan 1 w logu) | funkcjonalny |
| sprzęt (właściciel, obraz USB z PR-a): linia w Ustawieniach na IdeaPadzie („obsługuje”) i X230 („nie oddziela pracy stref”) | ręczny |
