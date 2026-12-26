# 0125. Klucz podpisu tylko dla gałęzi wydań

- Status: Przyjęty; wdrożony w 0.31.0 (przeniesienie sekretu robi właściciel, gdy 0.31.0 jest na Głównej)
- Data: 2026-12-26
- Dotyczy: ADR 0021 i 0022 (podpis, klucz Secure Boot), 0046 (aktualizacje przez sieć), 0090 (Beta); RYZYKA R91, R132; prośba właściciela

## Kontekst
Klucz, któremu ufa każdy zainstalowany K1, był sekretem całego repozytorium. Dostawał go każdy przebieg CI z gałęzi tego repozytorium, także na
PR-ze, czyli z kodem, którego nikt jeszcze nie scalił. Wystarczyło dopisać w PR-ze jeden krok, żeby ten klucz wynieść.

## Decyzja
1. **Środowisko GitHuba `release-signing`** z gałęziami `main` i `beta`. Używają go tylko zadania, które coś podpisują: `k1.yml`, `sklep.yml`,
   `ogloszenie.yml`, `robot.yml`. Zadanie z innej gałęzi działa bez środowiska. Reguły gałęzi pilnuje GitHub, nie plik workflow, więc PR jej nie
   ominie.
2. **PR dostaje klucz na jeden przebieg.** Budowa na PR-ze losuje własny klucz i podpisuje nim obrazy, więc testy przechodzą całą drogę
   podpisanego wydania (`test-m6`: MokManager, manifest). Żaden zainstalowany K1 takiego obrazu nie weźmie za aktualizację.
3. **`main` i `beta` bez klucza nie budują się wcale.** Wydanie bez podpisu odcięłoby zainstalowane K1 od aktualizacji.
4. **Kolejność przenosin:** sekret w środowisku od razu, sekret repozytorium znika dopiero, gdy workflow z tą decyzją są na `main`. Zaplanowane
   przebiegi (ogłoszenie, robot, Sklep) biorą plik workflow z `main`; bez klucza K1 na Głównej po 7 dniach nie sprawdziłby aktualizacji.

## Odrzucone
- Zatwierdzanie każdego wydania ręcznie („required reviewers”): robot wydaje w nocy sam (ADR 0047). Można to włączyć jednym kliknięciem.
- Podpis poza GitHubem: dalej „Później” (ADR 0056).

## Konsekwencje
- Obrazu USB z PR-a nie instaluje się na stałe: nie dostanie aktualizacji, a Secure Boot zna inny klucz. Do sprawdzania na sprzęcie służą wydania
  Bety.
- Kto może scalać do `main` albo `beta`, dalej może wydać podpisaną wersję. Przed tym chronią konto z kluczem dostępu i zwłoka 20 minut (R91).
