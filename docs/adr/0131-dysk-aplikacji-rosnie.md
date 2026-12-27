# 0131. Dysk aplikacji rośnie, gdy brakuje na nim miejsca

- Status: Przyjęty; wdrożony w 0.32.4
- Data: 2026-12-27
- Dotyczy: ADR 0042 T11 (dysk sesji, 2 GiB), 0066 (obrazy aplikacji), 0070 (Discord), 0090 Z1 (drzwi w jedną stronę — wyjątek), 0099 pkt 9
  (sesja oddaje miejsce); RYZYKA R87; zgłoszenie #191

## Kontekst
Discord na laptopie pokazywał w kółko „Update failed — retrying in … sec”. Na stanowisku (prawdziwy Discord, dysk ext4 2 GiB jak w strefie, przejście
z 1.0.176 na 1.0.177) ten sam napis pojawia się, gdy na dysku sesji zostaje 400 MiB, a w dzienniku Discorda jest `StorageFull`. Przy 600 MiB aktualizacja
przechodzi. Jedna wersja Discorda to 564 MiB, a przy aktualizacji stara i nowa leżą obok siebie; resztę dysku zajmują z czasem pamięć podręczna i pobrane
pliki. Sztywne 2 GiB prędzej czy później zatrzymuje więc każdą aplikację, która instaluje się sama.

## Decyzja
1. **VMM pokazuje strefie dysk 4 GiB** (`K1_STREFA_DYSK_KAWALKI` 65 536). Kawałki 32 768–65 535 to numery obiektów, które dotąd były wolne — tyle ich jest
   przed obrazami aplikacji, więc format skarbca się nie zmienia. Kawałek za końcem pustego dysku, którego nikt nie zapisał, to zera.
2. **System plików zaczyna od 2 GiB i rośnie sam** (`src/strefa/gosc/dysk_rosnie.c`, `EXT4_IOC_RESIZE_FS`), po 1 GiB: gdy wolnego jest mniej niż 1 GiB
   w sesji programu, który sam się instaluje (Discord), albo mniej niż 256 MiB w każdej innej. Strefa sprawdza to przed startem programu i co 30 s.
3. **Miejsce na komputerze** zajmują tylko zapisane kawałki, więc większy dysk nic nie kosztuje, póki jest pusty. Rezerwa systemu zostaje nietknięta.
4. **Dysk się nie zmniejsza** — ext4 nie umie tego w czasie pracy. Usunięte pliki i tak oddają miejsce (ADR 0099). „Wyczyść dane sesji” wraca do 2 GiB.
5. **Wyjątek od Z1** (ADR 0090; decyzja właściciela 2026-12-27): Beta powiększa dyski, zanim Główna umie je czytać. Powiększa tylko te, na których kończy
   się miejsce — a na nich aplikacja i tak już nie działa albo zaraz przestanie.

## Rozważone
- Zapas 10–20 % rozmiaru po zamknięciu aplikacji: 200–400 MiB to mniej, niż potrzebuje jedna aktualizacja Discorda.
- Od razu 4 GiB dla każdego: zbędne drzwi w jedną stronę dla sesji, którym nic nie brakuje.
- Czyszczenie pamięci podręcznej aplikacji: pomaga na chwilę i wymaga wiedzy o plikach każdej z nich.
- Większe uprawnienia sieciowe Discorda: ma zgodę „internet”, czyli każdy publiczny adres; przyczyna jest inna.

## Skutki
- Drzwi w jedną stronę: **dysk, który urósł**. Starsza K1 pokazuje strefie dysk 2 GiB, jądro strefy nie montuje na nim większego systemu plików i sesja
  startuje pusta, z danymi w pamięci. Kawałki w skarbcu zostają nietknięte: nowsza K1 otwiera ten sam dysk bez strat. Dysk, który nie urósł, czyta każda K1.
- Jedna sesja może zająć do 4 GiB w K1-DANE (R87).
- Testy: `test_dysk_rosnie` (kiedy i do ilu), `test_dysk_strefy`, `test_komunikat`, `test-strefa.sh` (pełny dysk rośnie, plik zza dawnego końca wraca po
  ponownym otwarciu), `test-powrot.sh` (dysk, który nie urósł, czyta Główna).
