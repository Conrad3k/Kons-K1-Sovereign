# 0135. Instalator: pewny zapis na dysk i zapasowa kopia systemu

- Status: Przyjęty; wdrożony w 0.33.6 (Beta)
- Data: 2027-01-01
- Dotyczy: ADR 0018, 0021, 0022 (A/B — uzupełnia), ADR 0057 (tryb ratunkowy), ADR 0102 (ocena dysków); RYZYKA R45, R46;
  zgłoszenie #218

## Kontekst
Instalacja na większości komputerów działała, ale gdy coś szło nie tak, nie dawała szans ani użytkownikowi, ani nam:
- **jeden błąd kończył wszystko** — chwilowy błąd portu USB albo jeden zły sektor przerywał zapis, a dysk był już wyczyszczony;
- zapis szedł przez pamięć podręczną jądra, a sprawdzenie czytało z tej samej pamięci — dysk, który gubi zapisy, przechodził próbę;
- kopiowano całe miejsce systemu (700 MiB), choć zajęta była część, więc instalacja trwała długo i dłużej narażała się na błąd;
- zaraz po instalacji było **jedno** miejsce z systemem: uszkodzone oznaczało komputer, który nie startuje;
- okno mówiło „Błąd zapisu” i nic więcej; dysk, który milczał, wyglądał tak samo jak zawieszony program;
- uszkodzony `grubenv` (plik, w którym GRUB pamięta miejsce startu) blokował aktualizację, choć system był cały.

## Decyzja
1. **Najpierw próba, potem czyszczenie.** Zanim zniknie pierwszy bajt, program zapisuje wzór w czterech miejscach dysku, czyta go
   z powrotem z samego dysku i przywraca stare bajty. Dysk, który odmawia zapisu, gubi go albo jest mniejszy, niż mówi, odpada
   z `K1_INST_BLAD_PROBA` — dane są nietknięte i okno to mówi.
2. **Jedna droga kopiowania** (`src/instalator/zapis.c`) dla instalacji i obu aktualizacji: po 1 MiB, z pominięciem pamięci podręcznej
   (`O_DIRECT`), każdy kawałek ze skrótem. Błąd odczytu albo zapisu powtarza się do czterech razy z przerwą, w kawałkach po 64 KiB.
   Na końcu wszystko czyta się z dysku i porównuje; MiB, który się różni, zapisuje się jeszcze raz.
3. **Przerwana praca idzie dalej:** co na dysku już jest i się zgadza, nie jest zapisywane drugi raz.
4. **Kopiuje się tylko zajęta część** miejsca A; podpisany skrót liczy się z bajtów na dysku docelowym, nie z pendrive'a.
5. **Zapasowa kopia od pierwszego dnia:** instalacja zapisuje system do obu miejsc. GRUB, który nie może wczytać `k1.efi`
   z jednego, próbuje drugiego, a tryb ratunkowy ma „Uruchom zapasową kopię”.
6. **Awaria, z którą można coś zrobić:** `INST_GOTOWE` i `INST_WYNIK` mówią, co zawiodło (pendrive czy dysk), przy którym etapie,
   na którym MiB i z jakim błędem jądra. Okno mówi po ludzku, co to znaczy dla dysku, pokazuje szczegóły i zapisuje raport na
   pendrive. Dysk, który milczy dłużej niż 20 s, ma własny wiersz.
7. **Uszkodzony sam `grubenv`** jest odtwarzany przy aktualizacji z pendrive'a, zamiast ją zatrzymywać.

Odrzucone teraz: instalacja na dysk zewnętrzny USB (osobna decyzja: nośnik, który wychodzi z komputera, zmienia model danych
i blokady); wybór innego systemu plików dla miejsc A/B (bez zysku dla użytkownika).

## Konsekwencje
- Instalacja pisze dwa razy tyle systemu, ale tylko zajętą część: w sumie mniej niż dotąd.
- Kopia w miejscu B jest tą samą wersją: „poprzednia wersja” pojawia się dopiero po pierwszej aktualizacji, jak dotąd.
- Cała logika zapisu jest czystą funkcją nad podanymi urządzeniami: `test_zapis_dysku` psuje je na wszystkie znane sposoby.
- Dyski o sektorze 4096 B są zapisywane całymi sektorami, ale sprawdzone tylko na hoście — takiego laptopa nie mamy.
- Drzwi w jedną stronę: brak — układ partycji i formaty się nie zmieniają, a starsze K1 czyta taki dysk.
