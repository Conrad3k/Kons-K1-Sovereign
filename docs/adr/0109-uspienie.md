# 0109. Uśpienie komputera

- Status: Przyjęty; wdrożony w 0.29.0
- Data: 2026-12-23 (korekta 2026-12-24, 0.29.8: pkt 7 i 10)
- Dotyczy: ADR 0014 (bateria), ADR 0017 (hasło), ADR 0061 (ekran zabezpieczeń), ADR 0096 (plany zasilania); SPEC §4, §7

## Kontekst
K1 umiał się tylko wyłączyć. Zamknięty laptop pracował dalej w torbie, a jądro było zbudowane bez uśpienia. Właściciel poprosił
o „Uśpij” w menu Start i o sen, który naprawdę oszczędza baterię — nie taki, jaki znają użytkownicy Windowsa, gdy laptop rano
jest ciepły i rozładowany.

Nowe laptopy nie mają już stanu S3, w którym resztę robi firmware. Mają S0ix („Modern Standby”): cały komputer schodzi w stan
bliski wyłączenia tylko wtedy, gdy **każde** urządzenie samo zaśnie. Windows w tym stanie dalej pobiera pocztę i aktualizacje; to one
budzą komputer w torbie. K1 niczego w tle nie robi, więc tego kłopotu nie ma — musi tylko dopilnować, by nic nie przeszkadzało
w zaśnięciu, i zauważyć, gdy coś jednak przeszkodziło.

## Decyzja
1. **Jądro usypia tak głęboko, jak firmware pozwala:** `SUSPEND` ze stanami `mem` (S3 albo S0ix — wybiera jądro) i sterownikami,
   bez których S0ix nie schodzi na dno: `AMD_PMC`, `INTEL_PMC_CORE`. Bez hibernacji: zapis pamięci na dysk wymagałby swapu i zostawiłby
   na dysku klucz magazynu (niezmiennik 3 zostaje).
2. **Usypia tylko nadzorca** (`sen.c`): po prośbie z menu Start, ekranu Ctrl+Alt+Del i ekranu hasła, po klawiszu uśpienia, krótkim
   naciśnięciu przycisku zasilania i zamknięciu pokrywy. Pokrywa nie usypia, gdy podłączony jest inny monitor; trwający zapis na
   dysku (instalacja, aktualizacja) i wyłączanie mają pierwszeństwo.
3. **Przyciski i pokrywę czyta nadzorca, nie `wejscie`** (`przyciski.c`). Bierze tylko urządzenia, które mają wyłącznie klawisze
   zasilania i uśpienia albo przełącznik pokrywy — nie ma w nich żadnej litery, więc nadzorca nadal nie widzi, co użytkownik pisze.
   To doprecyzowanie niezmiennika 7: klawiatury, myszy i gładziki czyta tylko `wejscie`.
4. **Najpierw ciemny ekran, potem sen.** Ekran wygasza obraz, wyłącza wyświetlacz i odpowiada; po pobudce obraz wraca z ciemności.
   Dopóki wyświetlacz jest zgaszony, klawisze nie trafiają do nikogo — ten, którym obudzono komputer, nie wpisze się w hasło.
5. **Z hasłem — sesja zablokowana, nie zamknięta.** Przed snem nadzorca zakłada blokadę: ekran nie rysuje niczego poza ekranem hasła
   i nikomu innemu nie daje klawiszy ani kliknięć; okna i strefy czekają pod spodem. Hasło sprawdza skarbiec, z tym samym limitem prób,
   i sam mówi o wyniku nadzorcy — nie przez ekran hasła. Gdy ekran hasła padnie, zostaje sama tapeta; gdy padnie ekran, nowy dostaje
   blokadę przed pierwszym klientem. Klucz magazynu zostaje w pamięci (inaczej sesja nie mogłaby trwać) — kto chce mieć go zamkniętego,
   ma „Zablokuj” i „Wyłącz”, które działają jak dotąd. Bez hasła po pobudce jest od razu pulpit.
6. **Bateria nie rozładuje się we śnie.** Przed każdym snem nadzorca nastawia budzik zegara sprzętowego: pierwsze spojrzenie po godzinie,
   potem tym rzadziej, im wolniej ubywa. Komputer budzi się z ciemnym ekranem na sekundę, sprawdza baterię i śpi dalej, a przy 5 %
   wyłącza się czysto (magazyn zapisany). Hibernacja po czasie byłaby wygodniejsza, ale patrz pkt 1.
7. **Fałszywa pobudka nie kończy snu.** Jeśli coś obudziło komputer przy zamkniętej pokrywie, K1 usypia go znowu, z coraz dłuższą przerwą
   (2, 5, 15, 60 s), i nie włącza ekranu — laptop w torbie nie grzeje się przez całą noc. Wyjątek (korekta): przycisk zasilania. Naciska go człowiek, a firmware
   po śnie potrafi dalej mówić „zamknięta”; obraz wraca, a gdy przez 30 s nikt niczego nie dotknie, K1 śpi dalej.
8. **Zły sen widać.** Po pobudce nadzorca liczy, ile trwał sen, ile ubyło baterii i jaka jego część minęła w najgłębszym stanie
   (`suspend_stats/last_hw_sleep`). Mówią to Ustawienia → Bateria i raport, razem z urządzeniem, które odmówiło zaśnięcia.
9. **Po pobudce każdy sprawdza swoje:** strefy dostają prawidłowy czas (ich zegar stał razem z procesorem), karta dźwiękowa wznawia
   strumień, sieć pyta o adres od nowa, gdy sen trwał co najmniej minutę, a lista urządzeń jest czytana jeszcze raz.

10. **Pobudka kończy się obrazem, nie prośbą o obraz** (korekta). Ekran mówi, kiedy karta naprawdę pokazała klatkę, a do tego czasu włącza wyświetlacz
   od nowa. Otwarta pokrywa i pierwsze naciśnięcie przycisku zasilania tuż po pobudce znaczą „nic nie widzę” i też włączają go od początku.

## Na później
- Usypianie po bezczynności i wybór, co robi pokrywa i przycisk — to nowe ustawienia, a więc osobna decyzja.
- Wyłączenie po długim śnie na baterii (dziś decyduje tylko poziom naładowania).

## Konsekwencje
- Kto ma zamknięty laptop z włączonym K1 i hasłem, ma klucz magazynu w pamięci — jak w każdym systemie z uśpieniem (`docs/RYZYKA.md`).
- W maszynie wirtualnej test sprawdza S3, s2idle i pokrywę (`scripts/test-sen.sh`, `testy/acpi/pokrywa.asl`); pobór mocy i karty graficzne — właściciel
  na laptopach.
- Drzwi w jedną stronę: brak. Nic nie jest zapisywane w skarbcu ani w K1-EFI.
