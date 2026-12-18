# 0091. Uszkodzone dane na dysku: start bez nich, a z pendrive'a — z danymi pendrive'a

- Status: Przyjęty; wdrożony w 0.22.4
- Data: 2026-12-16
- Dotyczy: ADR 0018 (instalator — korekta: wybór K1-DANE przy starcie z pendrive'a), ADR 0015 (skarbiec)

## Kontekst
Na ASUS Zephyrus G14 partycja K1 na dysku została uszkodzona. Dwie rzeczy zrobiły z tego system, którego nie da się
uruchomić:
1. Przy magazynie z hasłem skarbiec po poprawnym haśle zwracał „dane uszkodzone” albo „błąd odczytu”, a ekran logowania
   pokazywał każdy wynik inny niż 0 jako „Złe hasło” — w kółko, bez wyjścia.
2. Zasada z ADR 0018: przy dwóch K1-DANE (dysk i pendrive) skarbiec zawsze dostaje partycję z dysku. Start z pendrive'a
   trafiał więc w ten sam uszkodzony magazyn.

## Decyzja (właściciel, 2026-12-16)
1. Poprawne hasło, a magazyn nie do odczytania (`K1_MAG_USZKODZONY`, `K1_MAG_IO`): skarbiec przechodzi na dane tylko
   w pamięci (`K1_SKARB_RAM`) i odpowiada `K1_SKARB_USZKODZONY`; ekran logowania pisze „Dane na dysku są uszkodzone.
   Uruchamiam bez nich…”, pulpit startuje. Partycja zostaje nietknięta (nic nie jest zapisywane), następny start próbuje
   znowu. Inne błędy odblokowania: „Nie udało się odblokować”, nie „Złe hasło”.
2. Korekta ADR 0018: gdy skarbiec zgłosi dane tylko w pamięci mimo K1-DANE na dysku wewnętrznym, K1 wystartował
   z pendrive'a (dysk wpisu `BootCurrent`; bez niego — wszystkie nośniki z tym wydaniem są na USB), a pendrive ma jedną
   K1-DANE — nadzorca raz uruchamia skarbiec ponownie z partycją pendrive'a (`dane_z_pendrive`, `urzadzenia.c`).
   Partycja na dysku zostaje nietknięta; Instalator może wtedy zainstalować K1 na dysku od nowa.

## Konsekwencje
- Uszkodzony magazyn nie blokuje już startu ani z dysku, ani z pendrive'a.
- Pozycji „bez danych z dysku” w menu GRUB-a nie dodajemy: GRUB z pendrive'a potrafi wczytać `grub.cfg` z dysku
  (szukanie po `/.disk/info`), więc nowa pozycja nie byłaby widoczna na komputerze ze starszym K1 na dysku.
- Przy tym samym wydaniu na dysku i na pendrivie i bez `BootCurrent` K1 nie odróżni startu z pendrive'a — zostaje
  dawna zasada (dane z dysku), a przy uszkodzeniu — dane tylko w pamięci.
