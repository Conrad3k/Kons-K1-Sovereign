# Dwa języki: polski i angielski

K1 mówi po polsku albo po angielsku. Decyzja i powody: ADR 0100. Tu — jak to działa i jak dodać tekst.

**Zasada w jednym zdaniu:** kod, dzienniki, raporty i nazwy części systemu są po polsku; każdy tekst, który widzi użytkownik, ma
obok polskiego angielski — od pierwszego dnia, bo bez niego system się nie zbuduje.

## Gdzie użytkownik wybiera
- **Ekran powitalny** przy pierwszym starcie z pendrive'a (ADR 0101).
- **Ustawienia → Wygląd → Język.** Zmiana działa od razu we wszystkich oknach.

## Jak to działa
| Część | Co robi |
|---|---|
| `src/wspolne/k1_jezyk.h`, `.c` | `T`, `TS`, `TK`, `k1_t`, liczby i odmiana w obu językach; język jest jedną liczbą procesu |
| `jezyki/angielski/*.txt` | angielskie teksty, po pliku na część systemu; `wspolne.txt` — to, czego używa więcej niż jedna |
| `scripts/jezyki.py` | `sprawdz`, `brakuje`, `generuj`: czyta kod, pilnuje par, robi tabelę dla programów |
| `build/gen/k1_jezyk_dane.c` | tabela z budowy: skrót polskiego tekstu → angielski |
| `src/ekran/` | ustawienie `K1_UST_JEZYK`: rozsyła je wszystkim klientom, zapisuje z resztą ustawień w skarbcu (`zapis.c`) |
| `src/nadzorca/jezyk.c` | kopia języka i motywu w grubenv nośnika startu (`k1_jezyk=p` albo `a`, `k1_motyw=j` albo `c`) |
| `src/nadzorca/powitanie.c`, `src/instalator/` | język i motyw przechodzą na zainstalowany dysk |

**Droga zmiany:** Ustawienia → ekran (`USTAW` z `K1_UST_JEZYK`) → każdy klient ekranu dostaje `USTAWIENIE`, przybornik ustawia język
procesu i rysuje okno od nowa → ekran mówi nadzorcy (`JEZYK`) → nadzorca zapisuje kopię w grubenv.

**Przy starcie** jest odwrotnie: nadzorca czyta grubenv i mówi ekranowi (`JEZYK`), zanim otworzy się skarbiec — dlatego ekran hasła jest już
we właściwym języku. Gdy skarbiec się otworzy, liczy się jego ustawienie.

**Strefy** dostają język przy starcie sesji (`k1.jezyk=pl` albo `en`): Firefox, Discord i nazwy folderów sesji; motyw (jasny,
ciemny) — przy starcie i po każdej zmianie. ADR 0103, `strefa-srodek.md`. Osobne wersje językowe aplikacji: `sklep.md`.

## Jak napisać tekst
| W kodzie | Kiedy |
|---|---|
| `T("Menu Start")` | zwykły tekst: w wyrażeniu, w funkcji |
| `TS("Dzisiaj")` i `k1_t(tabela[i])` przy rysowaniu | stała tabela — tam nie wolno wołać funkcji |
| `TK("komputer", "Wyłącz")` | ten sam polski tekst, który gdzie indziej ma inny angielski |
| `k1_odmiana(n, TS("plik"), TS("pliki"), TS("plików"))` | rzeczownik po liczbie |
| `k1_znak_dziesietny()`, funkcje z `k1_liczba.h`, `k1_data_*` | liczby i daty: „12,5” i „12.5”, „22 grudnia” i „22 December” |
| wiersz tabeli `X(…)` z `k1_uslugi.h`, `k1_dokument.h`, `k1_czas.h` | bez `TS`: tabele czytają też skrypty; kolumny do tłumaczenia zna `TABELE_X` w `jezyki.py` |

Potem para w tabeli swojej części, w formacie `"polski" = "angielski"` (dla `TK`: `"Wyłącz" [komputer] = "Shut down"`).
`python3 -I scripts/jezyki.py brakuje` wypisuje brakujące wpisy gotowe do wklejenia.

**Zostają zwykłe napisy, bez `T`:** dziennik (`k1_log`), nazwy elementów dla testów (`k1_el`), nazwy programów i części systemu. Napis, który
wygląda jak tekst dla użytkownika, a nim nie jest, dostaje komentarz `/* k1: bez tłumaczenia — <powód> */`. Tekstu użytkownika
(nazwa pliku, notatka) nigdy nie przepuszcza się przez `k1_t`.

## Jaki angielski
- Krótko i zwyczajnie, tym samym tonem co polski: „Turn off the computer”, nie „Initiate system shutdown”. Zdania z małych liter
  („Start menu”, „Save a copy”), bez wykrzykników.
- Brytyjskie słowa i daty (colour, „22 December”), zegar 24-godzinny.
- Zmieścić się w tym samym miejscu: tekst dłuższy od polskiego o więcej niż jedną trzecią warto skrócić. Sprawdzają to podglądy na
  hoście i zrzuty po angielsku.
- Jedno pojęcie — jedno słowo. Angielskie nazwy pojęć K1 są w `docs/SLOWNIK.md`.

## Co pilnuje kompletu
1. **Budowa:** `jezyki.py generuj` odmawia, gdy tekst nie ma pary albo formaty (`%d`, `%s`) się różnią.
2. **Przed commitem i w `test-m1`:** `sprawdz-czytelnosc.py` woła `jezyki.py sprawdz` — także widoczne napisy poza `T`.
3. **Na hoście:** `test_jezyk` — szukanie w tabeli, odmiana, liczby, daty.
4. **W maszynie:** `scripts/test-jezyk.sh` przechodzi przez okna po angielsku; w obrazie testowym tekst bez pary trafia do
   dziennika („K1-JEZYK: polski tekst na ekranie po angielsku: …”), tak samo angielski, który się nie mieści i kończy „…”, a test wtedy nie przechodzi. Przełącza też język przy
   otwartych oknach. Zrzuty wszystkich okien po angielsku: `build/testy/jezyk-*.png`.

## Granice
- Po polsku zostają: dziennik i raport na pendrive, nazwy części systemu w Zasobach (obok jest angielskie objaśnienie) i opisy
  nowych wersji z sieci (po angielsku — jedno zdanie, że nowa wersja jest gotowa).
- Menu i błąd startu GRUB-a oraz ekran awarii jądra nie znają ustawień: pokazują oba języki naraz, bez polskich liter.
- Układ klawiatury (polski programisty) nie zależy od języka.
