# 0097. Fundamenty: Sklep gotowy na nowe aplikacje, szybszy dysk stref, listy wywołań karty

- Status: Przyjęty; wdrożony w 0.26.0
- Data: 2026-12-22
- Dotyczy: ADR 0064, 0066, 0070 i 0094 (Sklep), ADR 0042 i 0043 (VMM strefy), ADR 0007 i 0049 (klatki, karta graficzna),
  ADR 0036 (skarbiec, format 2), ADR 0090 pkt 3 (bez drzwi w jedną stronę); RYZYKA R18, R95, R98, R100, R128, R135

## Kontekst
Właściciel poprosił o wersję, która przygotuje K1 na dalszą rozbudowę: Sklep gotowy na następne aplikacje, sprawniejsze
strefy, dokumenty zgodne ze stanem i kilka ryzyk mniej. Przegląd kodu 0.25.12 pokazał trzy grupy spraw:
1. **Sklep znał jeden rodzaj aplikacji** — paczkę producenta z programem na Chromium (Discord). Program z pakietów Debiana
   wymagałby zmian w kodzie startu, nie wiersza w tabeli. Numery dekoderów i pośredników stref były wpisane ręcznie,
   a okno Sklepu mieściło pięć aplikacji. Nic nie mówiło, czego nowej aplikacji brakuje.
2. **Strefa czytała swój obraz po 4 KiB** — jeden odczyt z dysku na każdą stronę pamięci gościa — i na ten czas trzymała
   zamek całej maszyny: okno, klawiatura, grafika i sieć tej strefy czekały. Skarbiec zatwierdzał na dysku każde 64 KiB
   dysku sesji osobno.
3. **Klatki programów z kartą graficzną wpuszczały cały typ ioctl** `d` (około 150 wywołań jądra), choć każdy z nich używa
   dwudziestu kilku.

## Decyzja
### Sklep
1. **Skąd program** mówi wiersz aplikacji w `K1_APL_STREFY` (`src/strefa/gosc/aplikacja.h`): `WARSTWA` — z pakietów Debiana,
   ścieżka w obrazie; `PACZKA` — od producenta, a dane paczki są w osobnej tabeli `K1_APL_PACZKI`. Drugą sprawą jest silnik:
   `CHROMIUM` dostaje argumenty i osłony Chromium, `ZWYKLY` żadnych. Droga paczki (pobieranie, wersje) nie dotyczy programu
   z warstwy — nowe wersje daje mu robot aplikacji z obrazem.
2. **Numery liczą się z tabel.** Profil nowego wiersza to `K1_PROFIL_NASTEPNY`; profile dekoderów filmów i pośredników idą po
   nim same (`k1_uslugi.h`). UID-y w setkach: 1xx usługi, 2xx aplikacje, 3xx VMM-y, 4xx dekodery filmów, 5xx pośrednicy.
   Numer powtórzony, pominięty albo z cudzej setki nie przejdzie budowy. Te same tabele dają liczbę kanałów skarbca
   i dźwięku oraz deskryptorów w ich klatkach. Granica: 30 stref (zbiór stref to bity jednej liczby w komunikacie).
3. **Aplikacja próbna ma prawdziwy program** w swojej warstwie — małe okno na Waylandzie — więc `test-sklep.sh` sprawdza całą
   drogę programu z pakietów, nie tylko obraz.
4. **Komplet aplikacji sprawdza skrypt** (`scripts/sprawdz-aplikacje.py`, woła go `sprawdz-czytelnosc.py`): ikona, tabela pakietów, wersja, wiersz programu, test,
   opis. Przepis jest w `AGENTS.md`, rozdział 6.
5. **Katalog Sklepu zostaje w formacie 2** (32 wpisy, do trzech na aplikację). Większy wymaga nowego formatu, którego Główna
   nie przeczyta, więc czeka na potrzebę.

### Strefy
6. **Obraz czytają własne wątki VMM-a** (`src/strefa/blk.c`), jak dysk sesji: łańcuch bierze się i oddaje pod zamkiem, a sam
   odczyt — jeden na całą prośbę gościa, w częściach najwyżej po 1 MiB — idzie bez niego.
7. **Przerwanie tylko wtedy, gdy gość go chce** (`VRING_AVAIL_F_NO_INTERRUPT`): sterownik gościa, który właśnie opróżnia
   kolejkę, nie jest budzony drugi raz.
8. **Skarbiec zatwierdza paczkę zapisów jednym nagłówkiem.** VMM wysyła zmienione kawałki dysku po 16 naraz, skarbiec
   dopisuje rekordy i dopiero potem raz synchronizuje dane i nagłówek; odpowiedź „zapisane” idzie po tym, jak dotąd.
   Format na dysku się nie zmienia. Awaria w środku paczki zostawia stan sprzed niej — tak samo, jak przy jednym zapisie.

### Klatki
9. **Karta graficzna po numerach** (`src/nadzorca/ioctle_karty.h`): `ekran`, `filmy` i `posrednik` mają listy ioctl, których
   używa ich kod. Zgodność list z gotowymi programami sprawdza każda budowa (`scripts/sprawdz-ioctle.py`), bo brak na liście
   wyszedłby dopiero na prawdziwej karcie. To zwężenie niezmiennika 7, nie zmiana.
10. **Filtr wywołań** jest osobnym modułem (`src/wspolne/k1_filtr.c`), który testy uruchamiają na hoście. Ioctle stoją w nim
    pierwsze: jądro pamięta odpowiedź dla wywołań dozwolonych bez warunku, więc filtr wykonuje się właściwie tylko dla nich.
11. **Limit łączenia: 20 sekund** na połączenie strefy z serwerem (`src/strefa/polaczenia.c`); potem przeglądarka dostaje „host
    nieosiągalny”, zamiast czekać ponad dwie minuty.

## Konsekwencje
- Nowa aplikacja z pakietów Debiana to wiersze w tabelach, ikona, test i opis. Pierwszą wybiera właściciel.
- UID-y pośredników zmieniły się z 41x na 50x. Nigdzie nie są zapisane na dysku, więc powrót do starszej wersji jest
  bezpieczny.
- Obraz strefy ma cztery wątki więcej na maszynę. W emulacji nie widać, ile to daje na dysku laptopa — potwierdza to
  właściciel.
- Nowe wywołanie karty w kodzie wymaga wpisu na liście; bez niego system się nie zbuduje.
