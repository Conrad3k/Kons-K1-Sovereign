---
name: porzadki-k1
description: "Porządki w kodzie Kons K1 jednym przejściem — rozplątanie ukrytych i zbędnych powiązań, nadmiaru i wyjątków, z naciskiem na bezpieczeństwo (granice zaufania, klatki, fail closed), przypadki brzegowe i mierzoną optymalizację. Na start pyta właściciela, czy pracować samemu, czy z subagentami (tylko do czytania). Wynik: propozycja planu porządków dla właściciela, potem jej kroki jako osobne PR-y."
disable-model-invocation: true
argument-hint: "[część albo temat, np. „nadzorca”, „formaty komunikatów” — albo „krok N” zatwierdzonego planu porządków]"
---

# Porządki w K1

Najpierw przeczytaj `AGENTS.md` (przewodnik `kons-dev`): niezmienniki bezpieczeństwa, zasady czytelności, testy, scalanie
i raport. Ten skill ich nie zastępuje. Gdy się różnią, wygrywają `AGENTS.md` i dokumenty w repo.

Skill nie opisuje stanu systemu. Mapę kodu, tabele, formaty, numery wersji i listę testów bierzesz za każdym razem
z repo: `AGENTS.md`, `docs/MAPA-KODU.md`, `docs/PULAPKI.md`, `docs/ARCHITEKTURA.md`, `docs/TESTY.md`, `docs/SLOWNIK.md` i `docs/DO_ZROBIENIA.txt`. Przykłady
niżej pokazują tylko rodzaj problemu. Nie zakładaj, że dany plik albo stała nadal istnieje.

Traktuj to jako cel i doprowadź do końca.

## Po co?

- **Mniej czytania na zmianę:** nowa rzecz to wiersz w tabeli, a zmiana ląduje w jednym miejscu.
- **Mniej cichych pęknięć:** to, co musi się zmieniać razem, jest razem albo pilnuje tego test lub `_Static_assert`.
- **Mniejsza powierzchnia ataku:** mniej kodu, węższe klatki i mniej wyjątków to mniej miejsc na błąd.
- **Szybsze szukanie przyczyn:** jedna droga przez kod zamiast kilku podobnych.

## Stałe zasady

1. **Sposób pracy — zapytaj właściciela na początku.** Zanim zaczniesz analizę, zadaj właścicielowi jedno pytanie: pracować
   samemu w jednym czacie czy z pomocą subagentów. Podaj przy tym krótko, co proponujesz i dlaczego (ile części systemu
   obejmuje przejście, ile kontekstu zajmie). Do wyboru:
   - **sam** — kontekst oszczędzasz skryptami z dodatku i dziennikiem na dysku;
   - **z subagentami** — każdy dostaje jedną część systemu (np. jeden katalog z „Mapy kodu”) i to samo zadanie z kroków
     1–3, a zwraca znaleziska w formacie dziennika (miejsce w kodzie, co jest zbędne albo ryzykowne, dowód). Subagenci
     tylko czytają i liczą: zmiany w repo, commity, wypychanie, PR-y i scalanie robi wyłącznie główny asystent. Każde
     ich znalezisko sprawdzasz sam w kodzie, zanim trafi do planu.
   Bez odpowiedzi właściciela — pracujesz sam.
2. **Dwa rytmy pracy:**
   - Analiza (kroki 1–3) idzie jednym przejściem w jednym czacie, bez żadnej zmiany w repo, i kończy się propozycją
     planu dla właściciela.
   - Wykonanie (krok 4) idzie według zasad planów z repo (dziś: jeden krok = jeden czat = jeden PR do `beta`, ADR 0090).
     Każdy scalony krok zostawia gałąź gotową dla użytkownika (na `main` działa też robot).
3. **Tematy i zakres porządków ustala właściciel.** Bez jego „OK” na plan nie zaczynasz wykonania.
4. **Niezmienniki nie podlegają porządkom** (lista w `AGENTS.md` §4). Pomysł ich zmiany to ADR i decyzja właściciela,
   a nie krok porządków.
5. **Zachowanie zostaje takie samo**, poza błędami, które naprawia przebudowa. Dowodzą tego: testy, zrzuty wzorcowe
   i formaty bajt w bajt.

## 1. Zapytaj

Argument `krok N` oznacza, że plan już jest zatwierdzony. Przeczytaj dziennik (punkt A) i plan, potem przejdź do
kroku 4.

Poza rozplątaniem kodu możesz zrobić jeszcze dwie rzeczy:

| Dodatek | Co robi |
| --- | --- |
| **Komentarze** | Usuwa komentarze, które tylko powtarzają kod. |
| **Testy** | Usuwa testy, które nie złapałyby prawdziwego błędu, i naprawia te, które padają, choć błędu nie ma. |

Pokaż oba z dokładnie tymi opisami (jedno pytanie, wiele odpowiedzi) i zrób tylko wybrane. Bez argumentu zapytaj
w tym samym oknie o zakres: cały kod czy jedna część. Bezpieczeństwa, przypadków brzegowych i optymalizacji nie
proponujesz jako dodatków, bo są stałą częścią kroków 2–4.

## A. Warsztat (przed krokiem 2)

- **Katalog roboczy** poza śledzonymi plikami, np. `build/porzadki/` (sprawdź, że jest w `.gitignore`). Zapisz tu
  skrypty z dodatku. Pythona uruchamiaj przez `python3 -I`.
- **Dziennik** `dziennik.md` w tym katalogu, w formacie z przykładu w kroku 3. Dopisuj go po każdej części. Po
  ściśnięciu kontekstu najpierw czytasz dziennik i nie czytasz drugi raz kodu, który już w nim opisałeś. Dziennik
  nie przetrwa nowego kontenera, więc zatwierdzony plan musi być samodzielny.
- **Historia git.** Klon w kontenerze bywa płytki: sprawdź `git rev-parse --is-shallow-repository` i w razie potrzeby
  wykonaj `git fetch --unshallow origin beta main`. PR-y do `beta` scala się squashem (albo zwykłym scaleniem, gdy gałąź zawiera scalenie `origin/main` z `scripts/synchronizuj-bete.sh`).
- **Kolejność czytania (największa dźwignia):**
  1. Tabele i formaty, z których wynika reszta: listy usług i aplikacji, kanałów, profili klatek, typów komunikatów,
     układy formatów. `AGENTS.md` i `docs/MAPA-KODU.md` mówią, gdzie są.
  2. `Makefile`, wspólne skrypty budowy i testów, biblioteka testów QEMU.
  3. Szkielet danej części.

  Całe pliki czytasz tylko tam, gdzie szkielet albo skrypt wskazuje problem: wtedy `Read` z `offset`/`limit`
  i `Grep` zamiast czytania całości.
- Jedna część naraz, potem wpis w dzienniku i dopiero następna część.
- **Środowisko.** Zasady kontenera i testów w tle są w `CLAUDE.md` i `AGENTS.md`. W skrócie:
  - czekaj na długie testy poleceniem;
  - w trakcie testów nie rób innych wywołań i nie edytuj kodu;
  - drzewa robocze trzymaj pod krótką ścieżką.

## 2. Wypisz każdy problem

Niczego jeszcze nie zmieniaj. Przejdź przez kod z dwoma pytaniami: **czy te części powinny zmieniać się razem?**
oraz **czy stoją po tej samej stronie granicy zaufania?** Zapisz każde miejsce, w którym kod odpowiada źle.

### Ukryte powiązania

Części, które muszą zmieniać się razem, choć kod tego nie pokazuje.

- **Kopie wartości:**
  - numery deskryptorów zapisane w tabeli i jeszcze raz w programie;
  - UID-y, numery typów komunikatów;
  - rozmiary i przesunięcia formatów bez `_Static_assert`;
  - limity zapisane osobno u nadawcy i u odbiorcy;
  - nazwy zmiennych zapisane w dwóch językach (C i konfiguracja startowa, C i skrypt);
  - znaczniki testowe powtórzone w skryptach i w programie.
- **Teksty logów, na które czekają testy:** zmiana tekstu w C psuje test bez żadnego błędu kompilacji.
- **Stan ustawiany przez kogoś innego:**
  - ustawienia jądra i montowania zrobione przy starcie przez inny proces;
  - założenia o kolejności startu usług;
  - pliki tworzone przez skrypty budowy.
- **Kolejność wywołań, którą trzeba po prostu znać:**
  - co musi być pierwszą linią programu;
  - na którym końcu kanału ustawia się sprawdzanie nadawcy;
  - kiedy wolno zamknąć deskryptor;
  - kto kończy pracę pierwszy przy wyłączaniu.
- **Jedna funkcja rozrzucona po częściach:** moduł nadzorcy, usługa, pulpit, Ustawienia, test i dokument. W K1 to
  osobne procesy, więc rozwiązaniem **nie jest scalenie procesów**. Rozwiązaniem jest jedna tabela albo jeden
  nagłówek formatu we wspólnym kodzie, z którego wynika reszta.
- **Nazwy sklejane makrem (`##`):** grep ich nie znajdzie, więc zapisz, która tabela je tworzy.

### Zbędne powiązania

Części związane ze sobą, choć zmieniają się z różnych powodów.

- **Kierunek zależności.** Ustal z repo kolejność stabilności. Zwykle, od najbardziej do najmniej stabilnego:
  1. zamrożone formaty i kanały;
  2. wspólna logika;
  3. grafika i przybornik okien;
  4. usługi i nadzorca;
  5. aplikacje i testy.

  Nic nie dołącza rzeczy mniej stabilnej od siebie. Sprawdzaj to skryptem `graf.py`.
- Proces z większymi prawami (nadzorca) znający wnętrze formatu usługi albo część zależna od pól struktury innej
  części.
- Parametr ogólnej funkcji zrozumiały dla jednego wywołującego, np. tryb testowy w kodzie produkcyjnym poza miejscem,
  które na to pozwala.
- Płytki moduł, którego interfejs zmienia się razem z wnętrzem.

### Nadmiar

Części bez własnego powodu do zmiany.

- **Przelotki:** zmieniają się tylko wtedy, gdy zmienia się to, co opakowują.
- **Opcje i rozszerzenia, których nic nie zmienia.** Uwaga: tabela, której wymaga przepis K1 („nowa rzecz jako
  wiersz w tabeli”), nie jest nadmiarem, nawet z jednym wierszem.
- **Martwy kod.** `martwe.py` daje tylko kandydatów. Sprawdź tabele wskaźników i nazwy sklejane makrem.
- **Uprawnienia klatek (wywołania jądra, limity), których program nie używa.** To nadmiar z wartością
  bezpieczeństwa. Usuwasz tylko z dowodem: kod programu, wywołania biblioteki C, ścieżki błędów, testy klatek.
- Dokumenty o rzeczach, których już nie ma.

### Wyjątki

Kod dla jednej sytuacji zamiast reguły. Każdy to wymaganie, którego projekt nie uwzględnił; zapisz, jakie. Liczbę
wyjątków mierzy `wyjatki.sh`, a każde trafienie sprawdzasz ręcznie.

- `if` dla jednej wartości (jednej strefy, aplikacji, UID-u, karty);
- parametr dla jednego wywołującego;
- połknięty błąd: `(void)` na wyniku, `return 0` po błędzie, a w skryptach `|| true` i `2>/dev/null`;
- ponowienia i pauzy;
- wyłączone albo pominięte testy;
- znaczniki „tymczasowe” po terminie i wyjątki od limitów czytelności;
- gałęzie tylko dla emulatora. Te zostają, jeśli ich przyczyna leży poza K1 i jest opisana.

## Soczewka 1: bezpieczeństwo

Stosuj ją przy każdym problemie i każdej poprawce.

- **Granica zaufania.** Zapisz, przez którą granicę przechodzi problem: obcy kod → proces maszyny → nadzorca; usługa
  w klatce → nadzorca; aplikacja → usługa.
  - Poprawka nie przenosi parsowania niezaufanych danych do procesu z większymi prawami.
  - Poprawka nie łączy dwóch klatek w jedną, bo nowa klatka miałaby sumę uprawnień obu.
- **Kopie celowe zostają.** Nie scalasz ich, tylko oznaczasz w dzienniku „celowa kopia: powód/ADR”, a w kodzie
  jednym komentarzem, jeśli go brak. Przykłady:
  - Każdy odbiorca sprawdza komunikat pole po polu. Wspólna funkcja sprawdzająca: tak. Usunięcie sprawdzenia
    u odbiorcy: nie.
  - Dane z pamięci dzielonej kopiowane przed sprawdzeniem (ochrona przed zmianą w trakcie sprawdzania).
  - Ten sam warunek sprawdzany niezależnie przez dwie strony albo przez nasz kod i jądro.
- **Połknięty błąd na ścieżce bezpieczeństwa** (ustawienia jądra, montowanie, podpisy, sprawdzanie obrazów, klatki,
  szyfrowanie danych, TPM) łamie zasadę fail closed. To priorytet 1.
- **Profile klatek nigdy nie stają się szersze.** Przeniesienie kodu między usługami przenosi też jego wywołania
  jądra, więc porównaj profile przed i po. Zawężanie jest mile widziane, ale tylko z dowodem.
- **Zamrożone formaty** (na dysku, w sieci, w konfiguracji startowej, czytane przez starsze wersje K1): przebudowa
  kodu, który je czyta lub pisze, zostawia bajty identyczne. Pilnują tego testy zgodności i fuzzing. Krok, który
  dotyka drogi aktualizacji, idzie według zasad repo dla takich kroków (np. z wyłączonym automatycznym wydawaniem).
- **Sekrety i logi.** Przenosząc bufory, zachowaj wymazywanie sekretów. Każda nowa kopia sekretu to ukryte
  powiązanie. Przebudowa nie dodaje do logów treści, nazw ani kodów klawiszy.
- **Liczby.** Scalając funkcje, sprawdź znak i szerokość typów, mnożenie rozmiarów i obcinanie wartości.
- **Znaleziona dziura.** Repo jest publiczne, więc najpierw poprawka w osobnym PR-ze, z ogólnym opisem bez przepisu
  na atak. Odwołanie starszych wersji to decyzja właściciela.

## Soczewka 2: przypadki brzegowe "Edge Cases"

Przed przebudową każdego fragmentu wypisz w dzienniku jego przypadki brzegowe. Przy każdym wskaż test, który go
sprawdza: na hoście, fuzzing, negatywny w systemie albo w maszynie wirtualnej.

Brakujące testy powstają **przed** przebudową, w osobnym commicie, i muszą przejść na starym kodzie. To jest siatka
bezpieczeństwa.

Lista do przejścia:
- długości 0, 1, max, max+1; mnożenie rozmiarów; przesunięcie poza bufor; brak wyrównania;
- częściowy odczyt i zapis, przerwane wywołanie, koniec kanału;
- deskryptor dołączony, gdy nie powinien być (i odwrotnie); komunikat powtórzony albo nie po kolei;
- restart usługi w środku rozmowy, koniec nadzorcy, koniec maszyny w środku prośby;
- utrata zasilania w środku każdego trwałego zapisu (dane, miejsca startowe, konfiguracja startu);
- brak miejsca, mało pamięci;
- czas: brak sieci, cofnięty zegar, wygasłe podpisy i terminy;
- wiele naraz, aż do każdego limitu z tabel;
- tekst: obcięty UTF-8, nazwy od użytkownika i z dysku (nigdy w logu);
- sprzęt: brak urządzenia, dwa urządzenia, urządzenie znika i wraca, starsza i nowsza wersja sprzętu.

Błąd znaleziony przy okazji: jeśli naprawia go przebudowa, dobrze. Jeśli nie, osobny commit z testem regresji,
opisany w PR-ze. Poza tą listą nie szukasz błędów osobno.

## Soczewka 3: optymalizacja, tylko zmierzona

- **Mierzysz to, co da się zmierzyć w kontenerze:**
  - rozmiary programów i obrazów;
  - czasy budowy i testów;
  - liczbę uprawnień w profilach;
  - kopie dużych buforów, pętle odpytywania i budziki (bateria), przydziały pamięci w pętli.
- **Nie zmierzysz w emulacji:** płynności, opóźnień grafiki i dźwięku. Takie hipotezy idą do raportu jako „co
  sprawdzić na sprzęcie właściciela”, nie do kodu na wiarę.
- **Optymalizacja nie zdejmuje zabezpieczeń.** Kopia przed sprawdzeniem, sprawdzanie pole po polu, celowe pomijanie
  pamięci podręcznej i wymazywanie sekretów zostają.
- Liczby przed i po zapisz w dzienniku.

## 3. Przeprojektuj od podstaw

Zaprojektuj poprawki tak, jakby system od początku znał dzisiejsze wymagania. Szukaj jednej poprawki, która usuwa
kilka problemów; często wygląda zupełnie inaczej niż one. Wyjątków nie poprawiaj pojedynczo.

Typowe kształty poprawki w K1:
- jedna tabela `X(...)`, z której wynika reszta;
- jeden nagłówek formatu z `_Static_assert` i jedną funkcją sprawdzającą;
- kod dzielony przez dwie części przeniesiony do wspólnego kodu;
- wyjątek zamieniony na kolumnę tabeli.

Każdą poprawkę sprawdź tymi samymi pytaniami, nawet jeśli w kodzie wygląda lepiej:
- czy to, co zmienia się razem, ląduje razem, a to, co nie, nie jest związane?
- czy każda zależność prowadzi do czegoś stabilniejszego?
- czy żadna granica zaufania nie słabnie i żaden profil nie rośnie?
- czy limity czytelności są zachowane, a podział zrobiony przed rozbudową?

Poprawka, która zmienia architekturę (granica zaufania, kanał, format, niezmiennik), wymaga ADR-u.

Każdą poprawkę zapisz nad problemami, które rozwiązuje.

**Przykład dziennika** (wymyślony, pokazuje tylko kształt):

```md
- Zestaw klientów jednej usługi jako jedna tabela we wspólnym nagłówku. Nadzorca, usługa i klienci biorą z niej
  uprawnienia i limity.
  [granica: bez zmian — sprawdza nadzorca; brzegi: test 0/max+1 dopisany przed; miara: -2 wyjątki]
  - `src/nadzorca/<moduł>.c:120` ma `if (uid == ...)` dla jednego klienta.
  - `src/<klient>/<plik>.c:40` powtarza limit rozmiaru własną stałą.
  - `scripts/test-<część>.sh:88` czeka na tekst logu zapisany też w `<moduł>.c:131`.
- Przenieś kod dzielony przez dwie usługi do wspólnego kodu (zależność w stronę stabilniejszego).
  [granica: obie w klatkach; profile bez zmian]
  - `src/<usługa A>` dołącza nagłówek z `src/<usługa B>`.
- Celowa kopia (zostaje): proces maszyny sprawdza obraz niezależnie od nadzorcy (ADR …).
```

### Koniec analizy: propozycja dla właściciela

Z dziennika zrób szkic planu w formacie planów z repo: samodzielny, z celem, krokami, decyzjami i lukami. Każdy krok
podaje:
- co się zmienia i które problemy z dziennika usuwa;
- jakie testy siatki trzeba dopisać przed przebudową;
- ryzyko, w tym czy dotyka drogi aktualizacji;
- miary przed.

Właścicielowi napisz prostym językiem, co zyska (skutki, nie mechanika), co jest ryzykiem i o czym ma zdecydować.
Poproś o „OK” i **zatrzymaj się**. Plan trafia do repo dopiero po „OK”, zgodnie z zasadami planów.

## 4. Wykonaj krok planu

1. Start i oznaczenie kroku według zasad z `AGENTS.md`.
2. Miary przed (`wyjatki.sh`, `graf.py`, rozmiary, profile klatek) zapisz w dzienniku.
3. Siatka: brakujące testy przypadków brzegowych w osobnym commicie, zielone na starym kodzie.
4. Plik blisko limitu najpierw podziel (osobny commit), potem przebudowuj.
5. Przebudowa małymi commitami. Po każdym budowa bez ostrzeżeń i testy hosta danej części.
6. Usuń wyjątki, które przebudowa czyni zbędnymi. Zostaw te, których system nadal potrzebuje, z komentarzem
   o przyczynie spoza kodu.
7. **Jeśli wybrano Komentarze:**
   - Komentarze, które opisują implementację, np. `/* sort first so the binary search works */`, zmieniają się
     tylko wtedy, gdy zmienia się ona. Usuń je, nawet sformułowane jako „dlaczego”.
   - Komentarze o czymś spoza kodu (jądro, emulator, firmware, sprzęt, ADR, decyzja właściciela) zostają, bo kod
     tego nie pokaże.
   - Komentarze o obejściu problemu w naszym kodzie znikają razem z problemem.
   - **Zawsze zostają:** znaczniki sprawdzane skryptem czytelności, komentarz na górze programu usługi (zadanie,
     granica zaufania), oznaczenia celowych kopii.
8. **Jeśli wybrano Testy (na końcu, bo testy to siatka):**
   - testy, które powtarzają implementację, usuń;
   - testy związane z wnętrzem przepisz na zachowanie;
   - testy, które nie mogą paść, usuń;
   - testy z pauzą przepisz na czekanie na zdarzenie;
   - testu niestabilnego nigdy nie wyłączaj: szukaj błędu najpierw w harnessie, potem w systemie.
   - **Nigdy nie usuwaj:** testów negatywnych i złośliwych, celów fuzzingu, testów zgodności formatów.
   - Wzorce zrzutów zmieniasz tylko po „OK” właściciela.
   - Testów, które właściciel świadomie usunął, nie dodajesz z powrotem.
9. **Dokumenty razem z kodem:** opisy komponentów, mapa repo, słownik, opis testów i mapa kodu (`AGENTS.md` §3, `docs/MAPA-KODU.md`) (po
   przeniesieniu plików). Potem uruchom skrypt sprawdzający czytelność.
10. **Dowód, że zachowanie się nie zmieniło:**
    - testy z mapy „która część — który skrypt”;
    - zrzuty wzorcowe piksel w piksel;
    - sprawdzenie binariów;
    - sprawdzenie powtarzalności budowy przy zmianach w budowie;
    - porównanie profili klatek.

    Potem pełny komplet w CI i scalenie według `AGENTS.md` §9. Wpis w CHANGELOG w sekcji „Porządki”, z miarami przed
    i po.

## 5. Sprawdź i powtarzaj (przegląd na świeżo robi główny asystent)

Po każdym kroku zrób przegląd na świeżo:
1. Uruchom skrypty jeszcze raz i porównaj liczby z dziennikiem.
2. Przeczytaj raz cały diff (`git diff origin/beta...`) i szukaj:
   - szerszych profili klatek;
   - nowych połkniętych błędów i nowych pauz;
   - usuniętych sprawdzeń u odbiorcy;
   - zmienionych tekstów logów, na które czekają testy;
   - zależności pod prąd;
   - nowej kopii sekretu.
3. Nowe znaleziska: jeśli należą do tego kroku, poprawiasz od razu. Jeśli nie, idą do dziennika, a dalej do listy
   „na później” w repo, bo zakres planu jest zamrożony.

**Nie przestawaj, dopóki nie zostanie nic wartego poprawienia.** Analiza powtarza się, aż pełne przejście skryptów
i przeglądu nie znajdzie nic nowego. Wykonanie trwa, aż plan jest zamknięty. Po ostatnim kroku zrób jeszcze jedno
pełne przejście.

**Gotowe, gdy:**
- **W systemie zostało jak najmniej wyjątków.** `wyjatki.sh` przed i po to najlepsza miara postępu.
- Typowa zmiana ląduje w jednym miejscu (wiersz tabeli).
- Każde dołączenie jest rozsądne i nic nie dołącza rzeczy mniej stabilnej od siebie (`graf.py`).
- Żaden profil klatki nie jest szerszy, a żadna granica zaufania słabsza. Zamrożone formaty są bajt w bajt.
- Twój przegląd nie znajduje nic wartego poprawienia.
- Zachowanie jest takie samo jak na starcie, poza naprawionymi błędami: testy, zrzuty wzorcowe i CI są zielone.
- Raport dla właściciela według `AGENTS.md` §10 zawiera:
  - co zyskał system (skutki);
  - miary przed i po;
  - listę „co sprawdzić na sprzęcie” dla hipotez wydajności;
  - otwarte decyzje.

## Dodatek: skrypty (zapisz w katalogu roboczym)

Zakładają kod w `src/<część>/` i obcy kod w katalogu `zewnetrzne`. Jeśli układ repo się zmieni, popraw ścieżki na
górze skryptów.

### Szkielet

Cały kod bez ciał funkcji; mieści się w kontekście.

```bash
cd "$(git rev-parse --show-toplevel)" && for f in $(find src -name '*.c' -not -path '*/zewnetrzne/*' | sort); do echo "== $f"; awk '/^\{/{d=1;next} d&&/^\}/{d=0;next} !d' "$f" | grep -vE '^\s*(//|\*|/\*)|^\s*$'; done > build/porzadki/szkielet.txt
```

### graf.py

Kto dołącza czyje nagłówki między częściami `src/`. Argument: filtr części.

```python
import os, re, sys, collections
KOD, OBCE = "src", "zewnetrzne"
pliki = [os.path.join(d, f) for d, _, fs in os.walk(KOD) if OBCE not in d for f in fs if f.endswith((".c", ".h"))]
po_nazwie = collections.defaultdict(list)
for p in pliki: po_nazwie[os.path.basename(p)].append(p)
czesc = lambda p: p.split(os.sep)[1]
krawedzie, niejasne = collections.Counter(), set()
for p in pliki:
    for h in re.findall(r'#include "([^"]+)"', open(p, errors="replace").read()):
        obok = os.path.normpath(os.path.join(os.path.dirname(p), h))
        kand = po_nazwie.get(os.path.basename(h), [])
        swoje = [k for k in kand if czesc(k) == czesc(p)]
        cel = [obok] if os.path.exists(obok) else swoje or kand
        if not swoje and len(kand) > 1: niejasne.add(h)
        if cel and czesc(cel[0]) != czesc(p): krawedzie[(czesc(p), czesc(cel[0]), cel[0])] += 1
filtr = sys.argv[1] if len(sys.argv) > 1 else ""
for (a, b, h), n in sorted(krawedzie.items(), key=lambda x: (x[0][0], -x[1])):
    if filtr in a or filtr in b: print(f"{a:12} -> {b:12} {n:4}  {h}")
if niejasne: print("niejasne nazwy naglowkow:", " ".join(sorted(niejasne)))
```

### razem.py

Pliki z różnych części zmieniane razem. Wymaga pełnej historii. Argument: liczba commitów. Wynik `k/n` oznacza:
razem w k commitach z n możliwych.

```python
import subprocess, collections, itertools, sys
n = sys.argv[1] if len(sys.argv) > 1 else "400"
log = subprocess.run(["git", "log", f"-{n}", "--no-merges", "--name-only", "--format=tformat:@@"], capture_output=True, text=True).stdout
zmiany, pary = collections.Counter(), collections.Counter()
for c in log.split("@@"):
    f = sorted({l for l in c.split() if l.startswith("src/") and l.endswith((".c", ".h"))})
    if len(f) > 40: continue
    zmiany.update(f); pary.update(itertools.combinations(f, 2))
for (a, b), k in pary.most_common(200):
    if k >= 3 and a.split("/")[1] != b.split("/")[1]:
        print(f"{k:3}/{min(zmiany[a], zmiany[b]):3}  {a}  {b}")
```

### martwe.py

Funkcje bez `static`, których nikt nie wywołuje. To tylko kandydaci: sprawdź tabele wskaźników i nazwy sklejane
makrem.

```python
import os, re, collections
def pliki(*korzenie, kon=(".c",)):
    for k in korzenie:
        for d, _, fs in os.walk(k):
            if "zewnetrzne" not in d: yield from (os.path.join(d, f) for f in fs if f.endswith(kon))
tekst = {p: open(p, errors="replace").read() for p in pliki("src", "testy", "narzedzia", kon=(".c", ".h")) if os.path.exists(p)}
definicje = {m.group(1): p for p, t in tekst.items() if p.endswith(".c")
             for m in re.finditer(r"^(?!static\b)[a-z_][\w \*]*?\b([a-z_]\w*)\([^;]*$", t, re.M)}
uzycia = collections.Counter(w for p, t in tekst.items() if p.endswith(".c") for w in re.findall(r"\b[a-z_]\w*\b", t))
for f, p in sorted(definicje.items(), key=lambda x: x[1]):
    if uzycia[f] <= 1 and f != "main": print(f"{p}: {f}")
```

### wyjatki.sh

Liczba wyjątków w każdej kategorii, jako miara przed i po. Każde trafienie sprawdzasz ręcznie. Wzorce dopasuj, gdy
zmienią się znaczniki w zasadach czytelności.

```sh
#!/bin/sh
cd "$(git rev-parse --show-toplevel)" || exit 1
C="--include=*.c --include=*.h --exclude-dir=zewnetrzne"
licz() { printf '%-34s %5s\n' "$1" "$(eval "$2" | wc -l)"; }
licz "tymczasowe (k1: tymczasowe)"  "grep -rn 'k1: tymczasowe' src testy scripts $C --include=*.sh --include=*.py"
licz "limit (k1: limit)"            "grep -rn 'k1: limit' src testy $C"
licz "pauzy w C (sleep)"            "grep -rnE '\b(usleep|nanosleep|sleep|clock_nanosleep)\(' src $C"
licz "ponowienia (retry/ponow)"     "grep -rniE 'retry|ponow|ponaw|jeszcze raz' src $C"
licz "zignorowany wynik ((void)x())" "grep -rnE '\(void\) ?[a-z_]+\(' src $C"
licz "if dla jednej wartosci"       "grep -rnE '(strefa|nr|uid|numer)[a-z_]* *[!=]= *[0-9]+\b' src $C"
licz "kod tylko dla testu w C"      "grep -rnE 'TEST_|tryb_testu|k1-test-' src $C"
licz "#if 0 / wylaczony kod"        "grep -rnE '^#if 0' src testy $C"
licz "skrypty: || true"             "grep -rn '|| true' scripts --include=*.sh"
licz "skrypty: 2>/dev/null"         "grep -rn '2>/dev/null' scripts --include=*.sh"
licz "testy: time.sleep / sleep"    "grep -rnE 'time\.sleep|^\s*sleep [0-9]' testy scripts --include=*.py --include=*.sh"
licz "testy pominiete (pomin/skip)" "grep -rniE 'pomin|skip' testy scripts --include=*.py --include=*.sh --include=*.c"
```
