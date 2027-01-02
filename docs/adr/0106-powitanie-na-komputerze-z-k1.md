# 0106. Ekran powitalny także na komputerze, który ma już K1

- Status: Przyjęty; wdrożony w 0.28.5
- Data: 2026-12-22
- Dotyczy: ADR 0101 pkt 4 (kiedy się pokazuje) — korekta; ADR 0018 i 0091 (dane przy starcie z pendrive'a) — uzupełnienie

## Kontekst
Przy starcie z pendrive'a K1 bierze dane z dysku komputera, jeśli jest na nim K1 (ADR 0018). Taki magazyn ma już układ pulpitu,
więc ekran powitalny się nie pokazywał, a gdy magazyn miał hasło, pendrive kończył na ekranie hasła — bez drogi do Instalatora.
Właściciel chce powitania przy każdym pierwszym starcie pendrive'a, z informacją, że K1 już tu jest.

## Decyzja
1. **Pierwszy start pendrive'a poznajemy po jego pustej partycji danych** (pierwszy MiB z zer — tak samo sprawdza ją powiększanie).
   Nowy znacznik nie jest potrzebny, a ponowne nagranie pendrive'a znów daje powitanie.
2. **Na ten jeden start skarbiec dostaje partycję pendrive'a**, nie dysku. Powitanie przychodzi więc od razu, bez hasła do magazynu
   na dysku, który w tym czasie zostaje zamknięty i nietknięty.
3. **Krok „Jak chcesz używać K1?” mówi, że na tym komputerze jest już K1.** Wybór: „Zainstaluj od nowa” (Instalator, z jego własnym
   potwierdzeniem i ostrzeżeniem o plikach) albo „Użyj K1 z tego komputera”. Zaznaczone jest to drugie.
4. **„Użyj K1 z tego komputera”** kończy powitanie i otwiera magazyn z dysku — z hasłem, jeśli jest — tak jak każdy następny start
   tego pendrive'a.

## Konsekwencje
- Kto przerwie powitanie w połowie (wyłączy komputer), następnym razem dostanie od razu K1 z dysku: partycja pendrive'a nie jest pusta.
- Czy K1 wystartował z pendrive'a, mówi firmware (wpis, z którego ruszył). Gdy firmware tego nie mówi, a na dysku jest ta sama wersja
  K1, start przebiega jak dotąd: nie wiadomo, z czego wystartował komputer.
- Język i motyw wybrane w powitaniu zostają na pendrivie. K1 na dysku ma dalej swoje.
- Płyta nie ma partycji danych — na komputerze z K1 startuje jak dotąd. **Uzupełnienie (0.33.8):** gdy magazyn na dysku nie był jeszcze
  używany (świeża instalacja, płyta została w napędzie), powitanie z płyty mówi to samo co pkt 3, a „Użyj K1 z tego komputera”
  uruchamia komputer ponownie z dysku.
- Drzwi w jedną stronę: brak.
