# 0120. Sieć: ochrona ramek Wi-Fi, radio przy kablu, nowa karta z USB, router i zegar

- Status: Przyjęty; wdrożony w 0.31.0
- Data: 2026-12-26
- Dotyczy: ADR 0039 (sieć), 0041 (Wi-Fi), 0043 (sieć stref, D3), 0056 (czas serwera), 0060 (zgoda na urządzenie USB); RYZYKA R66, R69, R70, R74, R75,
  R85; decyzja właściciela (pakiet A)

## Kontekst
Kilka znanych słabości sieci K1 dało się zamknąć bez nowych usług: każdy na ulicy mógł rozłączyć Wi-Fi podrobioną ramką, radio słuchało także wtedy,
gdy działał kabel, „pendrive”, który udaje kartę sieciową, od razu stawał się drogą do internetu, strona w sesji Bank mogła atakować
router, a zegar z sieci nie jest podpisany.

## Decyzja
1. **Ochrona ramek zarządzających Wi-Fi (802.11w).** Gdy router ją ma i karta ją umie, K1 o nią prosi: rozłączyć może tylko ten, kto zna klucz
   sieci. Działają też sieci, które jej wymagają. Router, który ją ogłasza, a mimo to odmawia, dostaje jedną próbę bez niej, do końca tego
   uruchomienia. Nigdy po nowym, złym haśle.
2. **Radio odpoczywa, gdy działa kabel.** Po 5 s z adresem przez kabel nadzorca wyłącza radio, a po wyjęciu kabla włącza je od razu. To nie jest wybór
   osoby, więc K1 go nie zapamiętuje. Kto włączy Wi-Fi w Ustawieniach mimo kabla, ma je włączone do wyjęcia kabla.
3. **Nowa karta sieciowa z USB pyta**, tak jak nowa klawiatura (ADR 0060): do „Pozwól” zostaje wyłączona. Karty obecne przy starcie działają od razu.
   Odpowiedź pamięta się do wyłączenia komputera, po identyfikatorach i adresie karty.
4. **Router tylko dla zwykłej sesji** — nowa zgoda strefy `ROUTER`. Bank, Prywatna i aplikacje ze Sklepu widzą sam internet. Zmienia to D3 z ADR
   0043 („internet i router”).
5. **Zegar porównany z serwerem HTTPS.** Każde dobre ogłoszenie wydania przynosi czas serwera, z którego przyszło. Gdy zegar K1 różni się o ponad 2
   minuty, K1 bierze czas serwera, a potem wierzy zwykłym serwerom czasu tylko, gdy się z nim zgadzają. Ogłoszenie jest podpisane kluczem K1 i ważne
   7 dni, więc nawet przejęta strefa pobierania nie przestawi zegara dalej.
6. **AES do logowania WPA2 liczy się w stałym czasie**, bez tablic. Logowanie to kilkadziesiąt bloków, więc wolniejszy szyfr nie ma tu znaczenia.

## Odrzucone
- NTS (podpisany czas): TLS w usłudze sieci to duży, obcy kod tam, gdzie go nie ma.
- Zapamiętywanie zgody na kartę USB na stałe: znak karty da się podrobić, a ADR 0060 z tego samego powodu pyta po każdym starcie.
- Radio wyłączane także przy samym kablu bez adresu: kabel bez sieci odciąłby komputer od Wi-Fi.

## Konsekwencje
- Strona logowania w hotelu bywa na adresie routera: otwiera się w zwykłej sesji, w Banku i Prywatnej nie.
- Połączenie z Wi-Fi po wyjęciu kabla trwa kilka sekund dłużej niż dotąd, bo karta była wyłączona.
- Drzwi w jedną stronę: brak.
