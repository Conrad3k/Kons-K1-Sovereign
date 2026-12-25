# Sprzątanie w GitHub Actions

Dwa workflow, które usuwają z GitHuba to, co zostaje po CI. Żaden nie rusza **wydań** (Releases: ISO, obraz USB,
ogłoszenia, paczki aktualizacji) ani kodu.

| Workflow | Kiedy | Co usuwa |
|---|---|---|
| **Clean up artifacts** (`.github/workflows/sprzatanie-artefaktow.yml`) | codziennie, ręcznie i przy zmianie pliku na `main` | artefakty spoza K1 (nazwy bez „k1-”) i artefakty K1 (logi testów, obrazy z PR-ów) starsze niż 1 dzień — zwalnia limit miejsca konta |
| **Clean up runs** (`.github/workflows/sprzatanie-przebiegow.yml`) | tylko ręcznie | stare przebiegi workflow i śmieci (nieudane, anulowane, pominięte) — wpisy na liście Actions razem z ich logami i artefaktami |

## „Clean up runs” — jak uruchomić
1. GitHub → repo → **Actions** → po lewej **„Clean up runs”** → **Run workflow**.
2. Pola (opisy w Actions są po angielsku):
   - **Keep the runs of the last how many days** (`dni`) — przebiegi z ostatnich tylu dni zostają (domyślnie 30; 0 = usuń wszystkie stare);
   - **Also remove failed, cancelled and skipped ones at once** (`smieci`) — domyślnie zaznaczone (niżej, „Co usuwa”);
   - **Which runs** (`workflow`) — wszystkie (`all`) albo tylko jednego workflow (np. `k1.yml`);
   - **Only count, remove nothing** (`tylko_policz`) — zaznaczone: pokazuje, ile by usunął, i nic nie usuwa.
3. Zielony **Run workflow**. Wynik („Removed N of M runs” z podziałem: old, failed, cancelled, skipped) jest na stronie
   przebiegu, w podsumowaniu.

## Co usuwa
| Powód | Które przebiegi | Wiek |
|---|---|---|
| **old** — stary | każdy zakończony | starszy niż „dni” |
| **skipped** — pominięty (np. CI na PR-ze bez etykiety `testy`) | wszystkie | każdy |
| **cancelled** — anulowany (cancelled, stale; np. starszy przebieg zastąpiony nowszym) | wszystkie | każdy |
| **failed** — nieudany (failure, timed_out, startup_failure, action_required) | oprócz najnowszego przebiegu każdej gałęzi | każdy |

Śmieci (trzy ostatnie wiersze) — tylko przy zaznaczonym polu „Also remove failed…”.

## Czego nie usuwa
- najnowszego przebiegu każdego workflow — na liście Actions zawsze widać ostatni stan CI, robota, ogłoszenia dnia;
- najnowszego przebiegu każdej gałęzi, także nieudanego — czerwone CI na `main` i log błędu PR-a, nad którym ktoś
  pracuje, zostają, dopóki nie przyjdzie nowszy zakończony przebieg (pominięte i anulowane się nie liczą);
- przebiegów, które jeszcze trwają (robot sprawdza trwające budowy na `main`), i samego siebie.

## Ograniczenia
- Usuniętego przebiegu nie da się przywrócić: znikają jego log i artefakty (np. obraz USB z PR-a do sprawdzenia na sprzęcie).
- Token workflow ma ok. 1000 próśb do GitHuba na godzinę, więc jeden bieg usuwa najwyżej 900 przebiegów. Gdy zostało
  więcej, podsumowanie to mówi — wtedy uruchom go ponownie za godzinę.
- Uprawnienia: tylko `actions: write` (lista i usuwanie przebiegów); bez dostępu do kodu i sekretów.
