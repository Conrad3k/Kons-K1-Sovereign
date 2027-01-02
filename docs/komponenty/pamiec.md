# Pamięć komputera: kto ile dostaje i kto o tym decyduje

Jeden dokument o pamięci (RAM) w K1: z czego składa się to, co pokazują Zasoby, jak K1 dzieli pamięć między siebie i sesje, co robi, gdy
jej brakuje, i dlaczego duża aplikacja potrzebuje tyle, ile potrzebuje. Decyzje: ADR 0044 (balon), 0137 (ważność okien),
**0139 (podział z planem)**. Słowa: `docs/SLOWNIK.md`.

## Najkrócej
1. **Pierwszeństwo ma to, co widać.** Okno z fokusem dostaje pamięć pierwsze i oddaje ją ostatnie.
2. **Nikt nie dostaje obietnicy bez pokrycia.** Przydziały wszystkich sesji razem nigdy nie są większe niż to, co komputer ma dla sesji.
3. **Żadnej aplikacji nie obcina się nagle.** Najpierw oddaje się to, czego programy nie potrzebują (pliki pod ręką), potem jądro strefy
   ściska to, czego programy dawno nie dotykały — po trochu i tylko dopóki programy na to nie czekają.
4. **K1 patrzy do przodu.** Otwierająca się sesja od razu dostaje miejsce, którego potrzebowała poprzednio, a rosnąca — to, czego będzie
   potrzebować za kilka sekund.
5. **Pulpit ma swoje.** Części pamięci ekranu, powłoki i urządzeń wejścia jądro nie zabierze nawet przy pełnym komputerze: kursor i pasek
   działają dalej.

## Z czego składa się pamięć
```
cała pamięć komputera
├─ K1 i jego aplikacje        jądro, usługi, pulpit, okna K1, pliki w pamięci (tmpfs)
├─ sesja (każda otwarta aplikacja w strefie)
│   ├─ programy w strefie      to, czego aplikacja używa — i czego nie da się zabrać bez ściskania
│   ├─ pliki pod ręką          to, co aplikacja przeczytała z dysku, trzymane na wypadek następnego razu (do odzyskania)
│   ├─ VMM                     program K1, który prowadzi maszynę strefy (kilkadziesiąt MiB)
│   └─ obrazy i filmy          pośrednik grafiki i dekoder filmów tej strefy
├─ rezerwa K1                  768 MiB na komputerze do 6 GiB, 1 GiB od 6 GiB — sesje jej nie dostają
└─ wolne
```
**Jak to czytać w Zasobach** (Pamięć → „Kto zajmuje pamięć”, gdy działa jakaś sesja): jeden pasek to cała pamięć komputera. Szary kawałek
to K1, każda sesja ma swój kolor, a jaśniejsza część jej koloru to pliki pod ręką, które K1 odbierze, gdy ktoś będzie ich miejsca
potrzebował. Wiersze pod paskiem — sesje, „K1 i jego aplikacje”, „Wolne” — dodane do siebie dają całość. **Przydziału** (ile sesja mogłaby
w tej chwili dostać) okno nie pokazuje: zmienia się co sekundę i jest planem K1, nie zużyciem; jest w logu.

Liczby sesji daje nadzorca co sekundę (`STREFA_PRZYDZIAL`: a — wszystko, co sesja zajmuje, b — przydział, d — pliki pod ręką z a). „Wszystko”
to pamięć gościa w K1, VMM oraz dekoder i pośrednik tej strefy, według jądra K1 (klatki). Jedna reguła dla całości, usług i sesji (`pamiec_uzyta`,
`grupa_uzyta`): pliki, które K1 sam trzyma w pamięci podręcznej i może w każdej chwili zrzucić, nie liczą się jako zajęte. Dlatego wiersz sesji
na liście „Usługi i aplikacje”, jej wiersz pod paskiem i okienko „Mało pamięci” mówią to samo.

## Jak strefa dostaje pamięć
- Gość startuje z **górną granicą** (pamięć komputera bez rezerwy K1, najwyżej ostatnia kolumna jego wiersza `K1_STREFY`), ale **balon** zostawia
  mu tylko **przydział**. K1 trzyma naprawdę tylko te strony, których gość dotknął; wolne gość oddaje sam po 1–2 s (zgłaszanie wolnych stron).
- **Dlaczego przydział, a nie sama granica:** jądro strefy trzyma w wolnej pamięci każdy przeczytany plik. Gość, który myśli, że ma 3 GB,
  przy starcie zajmuje 3 GB, choć jego programom wystarcza jeden. Dwa takie goście naraz brały cały komputer 4 GB, a po chwili oddawały.
- Twarda granica to `memory.max` klatki VMM-a. Liczby, które podaje gość, tylko kierują podziałem (RYZYKA R89, R90).

## Podział — co sekundę i od razu, gdy coś się zmieni
`strefy_balon.c` zbiera liczby, czysta funkcja `pamiec_rozdziel` (`pamiec_stref.c`) odpowiada. Od razu — gdy otwiera się sesja, zmienia się
okno z fokusem, strefa się chowa albo pokazuje, albo gdy na pamięć czekają programy K1 lub ważnej strefy (**nacisk**).

**1. Plan.** Ile jest dla sesji = to, co K1 ma wolne + to, co trzymają sesje − rezerwa. Z tego po kolei:
- każda sesja to, czego **potrzebuje** (programy i jądro strefy), i mały zapas; okno z fokusem i sesja, która się otwiera, nie mniej niż pamięć
  na start;
- potem **wygoda** według ważności (równie ważnym — w proporcji do tego, ile każdej brakuje): tyle wolnego, żeby programy nie czekały, i miejsce na to, czego sesja będzie potrzebować za 3 s (z tego,
  jak szybko rośnie); programy, które już czekają, dostają 256 MiB więcej od razu;
- reszta według wag — na pliki pod ręką. Gdy jest jej dużo (ponad 2 GiB ponad wygodę), balon znika całkiem.

**2. Gdy nie starcza nawet na potrzeby** — **ścisk**: jądro strefy pakuje strony, których programy nie dotykały, w zram (zajmują mniej więcej
jedną trzecią). Najpierw schowane (192 MiB na sekundę), potem grające i widoczne (64 MiB na sekundę), nigdy okno z fokusem ani sesja, która się
otwiera. Ścisk staje, gdy programy tej strefy czekają na pamięć dłużej niż 150 ms na sekundę, i nie wraca przez pół minuty. Strefa
ściśnięta do dna (połowa pamięci na start i tablice jądra) zostaje tam, dopóki pamięci brakuje.

**Plan nie zależy od tego, jak balony stoją teraz** — tylko od potrzeb, ważności i pamięci komputera. Gdy nikt niczego nie chce, balony stoją
w miejscu; reguła „najpierw temu, kto ma teraz najmniej wolnego” przerzucałaby tę samą pamięć tam i z powrotem co sekundę.

**3. Ruch balonów.** Przydział rośnie od razu, ale tylko tak daleko, jak K1 ma pamięć teraz. Maleje od razu o to, czego gość jeszcze nie
dotknął, a o to, co trzyma — najwyżej o **jedną czwartą na sekundę** (nie mniej niż 128 MiB i nie więcej niż krok klasy). Tak nie powstaje
„nagle połowa pamięci mniej”, po której program się kończy.

| Klasa | Kto | Zapas | Wygoda | Krok w dół | Waga reszty | Ścisk |
|---|---|---|---|---|---|---|
| okno z fokusem | okno, w którym pracuje użytkownik (gui: `STREFA_FOKUS`) | 256 | 768 | 256 | 6 | nigdy |
| widoczna | widać ją na ekranie (VMM: `STREFA_WAZNOSC`) | 256 | 512 | 256 | 4 | 64 |
| grająca | słychać ją albo pobiera dla K1 | 256 | 320 | 512 | 2 | 64 |
| schowana | zminimalizowana, zasłonięta | 128 | 192 | 1024 | 1 | 192 |

Liczby w MiB (ścisk i krok: na sekundę). To jedna tabela `KLASY`; progi — tabela `PROGI` tuż pod nią.

## Otwieranie dwóch aplikacji naraz
Najtrudniejsza chwila dla małego komputera: obie czytają setki megabajtów, obie rosną, a tylko jedna ma fokus.
- Przydział nowej sesji jest gotowy, **zanim** ruszy jej jądro: pamięć na start albo tyle, ile potrzebowała przy poprzednim otwarciu od startu
  komputera (pierwsze 2 minuty; najwyżej dwa razy pamięć na start).
- Przez 45 s od startu sesja jest traktowana jak otwierająca się: nikt jej nie ściska i nie schodzi poniżej pamięci na start, także gdy fokus
  ma inne okno.
- Przez pierwszą minutę i zawsze, gdy pamięć strefy szybko się zmienia, VMM podaje liczby co sekundę, nie co kilka.
- **Procesor:** strefa, której nikt nie widzi ani nie słyszy, ustępuje procesora widocznym (nice 5 zamiast 0). Nic nie traci, gdy procesor jest wolny.
- Kolejna sesja rusza dopiero, gdy K1 ma dla niej miejsce razem z tym, co już obiecał poprzednim (`strefy_na_nowa`); inaczej gui mówi,
  że brakuje pamięci.

Model na hoście (`test_pamiec_starty`; komputer 4 GB, Przeglądarka i Discord otwarte w tej samej chwili, liczy się to, ile i jak długo
brakowało pamięci programom Discorda):

| Przypadek | 0.33.6 | podział z planem |
|---|---|---|
| obie naraz, Discord schowany za Przeglądarką | 37,3 GiB·s | 0 |
| obie naraz, okna obok siebie | 18,7 GiB·s | 0 |
| Przeglądarka, gdy Discord już działa | 1,5 GiB·s | 0 |

## Nacisk na pamięć (PSI)
Jądro mierzy, jak długo programy stoją, bo czekają na pamięć.
- **K1:** wyzwalacz w `memory.pressure` korzenia cgroup budzi nadzorcę, gdy programy czekały 100 ms w ciągu sekundy. Zakłada go
  `nacisk_start()` — **przed** klatką nadzorcy, bo okno krótsze niż 2 s jądro daje tylko procesowi z `CAP_SYS_RESOURCE`. Przez 5 s rezerwa
  jest o 256 MiB większa, a podział liczy się od razu.
- **Strefa:** `gosc` czyta `/proc/pressure/memory` i mówi VMM-owi („nacisk N”), VMM nadzorcy (`STREFA_WAZNOSC`).

## Gdy pamięci naprawdę nie ma
1. Nikt nie może oddać więcej, a K1 ma mniej niż **połowę** rezerwy albo sesja, którą widać lub słychać, ma mniej, niż potrzebuje (2 s z rzędu):
   okienko **„Mało pamięci”** z sesjami i „Zamknij” (najwyżej raz na 2 minuty).
2. K1 ma mniej niż **ćwierć** rezerwy (3 s z rzędu): nadzorca **prosi** najmniej ważną sesję z największą pamięcią o zamknięcie, jak przycisk „X”,
   i daje jej 15 s na zapisanie swoich rzeczy. Nigdy sesji z fokusem.
3. Sesja nie zdążyła albo K1 ma mniej niż ósmą część rezerwy: nadzorca ją kończy. Gui mówi, która i dlaczego.
4. Ostatnia linia to jądro K1: `oom_score_adj` VMM-a 800 w tle i 500 z fokusem (usługi K1: 0), a usługi, które widać i słychać (ekran, gui,
   wejście, dźwięk, obrazy stref — `PIERWSI` w `profile.c`), mają po 32 MiB, których jądro nie zabiera (`memory.min`, kolumna `chronione`).

Wewnątrz strefy brak pamięci kończy kartę przeglądarki albo proces pomocniczy aplikacji, nie główny program (`strefa-srodek.md`).

**Obietnica balonu ma termin:** balon, który przez 5 s się nie ruszył, przestaje się liczyć; K1 bierze od innych, a o tego pyta znów po 10 s.

## Ustawienia pamięci w strefie
- **zram** wielkości pamięci gościa (najwyżej 4 GiB) zamiast pliku wymiany: rzadko używane strony zajmują ok. jednej trzeciej.
- `vm.swappiness` = 150 i `vm.page-cluster` = 0: ściśnięcie i rozpakowanie strony w pamięci jest tańsze niż ponowne czytanie pliku z dysku
  (szyfrowanego, przez VMM), więc jądro chętniej ściska nieużywane strony, niż wyrzuca pliki programu, i nie wczytuje sąsiadów na zapas.
- Obrazy bazowy i aplikacji VMM czyta z pominięciem pamięci podręcznej K1 (`O_DIRECT`): blok jest w pamięci raz, u gościa (ADR 0051).

## Dlaczego Discord bierze więcej niż „400–500 MB z Windowsa”
Discord to przeglądarka Chromium ze stroną w środku — kilka procesów, z których każdy ma własny silnik. Prawdziwy Discord na stanowisku
(1.0.177, ekran logowania, `docs/TESTY.md`): **566 MiB**, z tego 321 MiB pamięci programu i 227 MiB jego własnych plików (kod silnika,
czcionki, obrazy).
- Menedżer zadań Windows pokazuje przy procesach tylko pierwszą z tych liczb (pamięć prywatną); pliki programu liczy w pamięci systemu.
  Porównywalne z „400–500 MB” jest więc 321 MiB plus to, co dochodzi po zalogowaniu.
- K1 pokazuje wszystko, co sesja kosztuje: programy, pliki, jądro strefy, VMM i grafikę. Osobna maszyna na aplikację to cena izolacji:
  kilkadziesiąt MiB jądra i usług strefy oraz VMM.
- Sprawdzone i bez znaczenia: duże strony pamięci (THP) — 14–18 MiB różnicy; nie one powiększają Discorda.
- Co naprawdę pomaga: gdy pamięci brakuje, jaśniejsza część paska (pliki) wraca do K1 od razu, a schowany Discord jest ściskany.

## Log i raport
| Wiersz `K1-NADZORCA` | Co znaczy |
|---|---|
| „rozdzielacz: K1 ma N MiB (rezerwa R); cel balonu: strefa S M MiB, …” | podział zmienił czyjś przydział (najwyżej jeden wiersz na sekundę) |
| „nacisk na pamięć: jądro da znać…” | wyzwalacz działa; inaczej „nacisk na pamięć: …” z błędem |
| „programy czekają na pamięć — rezerwa większa o 256 MiB” | jądro zgłosiło nacisk |
| „strefa N: balon stoi na A z B MiB — nie liczę na resztę” | obietnica minęła |
| „mało pamięci: K1 ma N MiB (rezerwa R)…” i „pamięć na końcu — …” | okienko; stan każdej strefy |
| „brak pamięci: K1 ma N MiB — proszę strefę S o zamknięcie” / „— zamykam strefę S” | krytyczny brak |

Zasoby zapisują raz na sesję „strefa N: zajmuje A MiB, z tego pliki B MiB (przydział C MiB)”. `STREFA_PAMIEC` częściej niż co 0,5 s jest
odrzucana, raz z wpisem.

## Testy
| Test | Co sprawdza |
|---|---|
| `test_pamiec_stref` | zasady podziału i 20 000 losowych układów: suma przydziałów nigdy ponad komputer, okno z fokusem nigdy ściskane, ruch w dół najwyżej o krok |
| `test_pamiec_starty` | dwie aplikacje otwierane naraz na 4 i 8 GB (model z krzywymi startu): nikt nie czeka, K1 ma swoje |
| `test_pamiec_przebieg` | minuta pracy pięciu stref: okno, do którego użytkownik wraca, ma swoją pamięć po 2 s; 5000 losowych układów: gdy nikt niczego nie chce, balony się uspokajają |
| `t_nacisk`, `t_chroniona` (w systemie) | wyzwalacz jądra naprawdę budzi nadzorcę; pulpit ma `memory.min` |
| `test-strefa.sh` | balon prawdziwego gościa, rozdzielacz przy braku pamięci, Zasoby, „Mało pamięci” i zamknięcie sesji |

Płynność na prawdziwym komputerze sprawdza właściciel (emulacja jej nie pokaże); progi zmienia się w tabelach `KLASY` i `PROGI`, a nową
zasadę — najpierw w modelu.
