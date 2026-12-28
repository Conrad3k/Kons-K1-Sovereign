# 0132. Spotify ze Sklepu

- Status: Przyjęty; wdrożony w 0.32.6
- Data: 2026-12-27
- Dotyczy: ADR 0064 pkt 5 (plików producenta nie rozpowszechniamy), 0070 (Discord: droga `PACZKA`), 0097 (przepis na aplikację), 0103 (język),
  0131 (dysk rośnie); RYZYKA R119

## Kontekst
Właściciel poprosił o Spotify w Sklepie, z lekcją z Discorda: zapas miejsca na aktualizacje i dysk, który rośnie. Fakty sprawdzone na prawdziwej
paczce i na stanowisku (2026-12-27, Spotify 1.3.4.258 dla Linuksa):

- Spotify wydaje program dla Linuksa tylko we własnym repozytorium Debiana (`repository.spotify.com`). Stałego adresu „najnowsza wersja”, jak ma go
  Discord, nie ma. Spis `Packages` podaje wersję, plik, rozmiar i SHA-256. Pakiet `.deb` ma 171 MiB, po rozpakowaniu 386 MiB; nowa wersja wychodzi
  mniej więcej raz w miesiącu. Program sam się nie aktualizuje.
- To zamknięty program na silniku Chromium (CEF). Działa na Waylandzie, sam dostaje język z `--lang` i `LANGUAGE`.
- **Bez szyny sesji D-Bus nie pokazuje okna w ogóle.** Przed otwarciem okna prosi szynę o swoją nazwę i czeka na odpowiedź we własnej pętli. Gdy szyny
  nie ma, funkcja zwrotna GLib wychodzi od razu, a pętli nikt nie kończy: program żyje, zajmuje procesor i nic nie rysuje.
- Przycisk „Zaloguj się” otwiera przeglądarkę komputera (`xdg-open`), której strefa nie ma. Ten sam ekran pokazuje jednak kod QR: skan telefonem loguje bez
  przeglądarki.

## Decyzja
1. **Wiersz `K1_STREFY`**: strefa 9, internet i głośniki, 768 MiB na start. Bez mikrofonu, plików, rozmów i powiadomień — Spotify ich nie potrzebuje.
2. **Program jest paczką producenta** (`PACZKA`), którą strefa pobiera sama; w Sklepie leżą tylko biblioteki z Debiana.
3. **Drugi rodzaj źródła paczki, `SPIS_APT`**: strefa czyta spis repozytorium producenta, bierze najnowszą wersję pakietu (porządek wersji Debiana) i jego
   `.deb` spod tego samego adresu głównego. Rozmiar i SHA-256 muszą się zgadzać ze spisem. Z pakietu bierzemy tylko folder programu; skryptów
   instalacyjnych i dowiązań nikt nie czyta ani nie uruchamia. Droga Discorda (`PRZEKIEROWANIE`) zostaje, jaka była.
4. **Paczka idzie na dysk, nie do pamięci strefy**: do pliku bez nazwy, potem kawałkami do folderu nowej wersji. Tak samo u Discorda. Strefa z 768 MiB
   nie zmieściłaby 171 MiB paczki i 386 MiB programu obok siebie w pamięci.
5. **Miejsce na aktualizację**: dysk rośnie do 4 GiB, a wolny 1 GiB czeka na następną wersję (ADR 0131). Gdy mimo to zabraknie miejsca na dwie wersje, stara
   znika — ale dopiero, gdy cała nowa paczka jest pobrana i sprawdzona. Zła paczka nigdy nie zabiera działającej wersji.
6. **Szyna sesji w strefie** (`gosc/szyna.c`): `dbus-daemon` z Debiana, tylko w warstwie Spotify i tylko w tej strefie, jako użytkownik sesji. Nie
   uruchamia żadnych programów na życzenie. Inne aplikacje dalej jej nie mają.
7. **Ustawienia K1 na pierwszy start**: zamknięcie okna kończy program (w strefie nie ma zasobnika), a muzyka w pamięci podręcznej zajmuje najwyżej 1 GiB.
8. **Znak**: logo Spotify, białe na zielonym kole (#1DB954), jak przy Discordzie (decyzja D4 z ADR 0070).

## Rozważone
- **Spotify w przeglądarce** (open.spotify.com): wymaga zamkniętego modułu DRM w Firefoksie, a właściciel prosił o aplikację w Sklepie.
- **Pakiet Snap albo Flatpak**: ten sam program z drugim systemem uruchamiania dookoła.
- **Sprawdzanie podpisu repozytorium (InRelease, OpenPGP)**: cały czytnik OpenPGP w strefie dla ochrony przed podmianą na serwerze, który i tak podaje klucz.
  Zostaje HTTPS i jeden stały host; suma ze spisu chroni przed uciętym albo pomylonym plikiem.
- **Własna mała szyna zamiast `dbus-daemon`**: 34 pakiety warstwy zamiast 29 to 0,2 MiB, a własny kod protokołu trzeba by utrzymywać.
- **Otwieranie linków logowania w Przeglądarce K1**: logowanie wraca do programu przez adres na tym samym komputerze, a strefy się nie widzą. Kod QR działa bez tego.
  [korekta: ADR 0133 — link otwiera przeglądarka w strefie Spotify]

## Skutki
- Drzwi w jedną stronę: dysk sesji Spotify, który urósł (jak w ADR 0131). K1 bez tego wiersza nie pokazuje Spotify, a jego dane czekają w skarbcu.
- Zamknięty program od producenta, bez sprawdzania treści — jak Discord (R119). Chroni przed nim granica maszyny.
- Testy: `test_aplikacja_spis`, `fuzz_aplikacja_spis`, `test_rozpakuj` i `fuzz_rozpakuj` (pakiety `.deb`), `scripts/test-spotify.sh`, prawdziwy Spotify na stanowisku.
