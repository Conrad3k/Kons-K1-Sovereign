# 0133. Linki aplikacji otwiera przeglądarka w tej samej strefie

- Status: Przyjęty; wdrożony w 0.32.7
- Data: 2026-12-28
- Dotyczy: ADR 0132 (Spotify: zmienia „Rozważone”, ostatni punkt), 0066 (warstwy obrazu), 0050 (warstwa przeglądarki w miejscu A/B),
  0070 (HTTP CONNECT w przekaźniku); RYZYKA R119, R150

## Kontekst
Właściciel zgłosił po 0.32.6, że Spotify pokazuje „Brak internetu” z kodem `accounts:4`, a „Zaloguj się” chce otworzyć przeglądarkę, której strefa nie ma.
Fakty sprawdzone na stanowisku z prawdziwym Spotify 1.3.4 (2026-12-28):

- **`accounts:4` to brak karty sieciowej, nie brak sieci.** Chromium pyta jądro o karty. Gdy widzi samą pętlę zwrotną, mówi stronie, że komputer jest
  poza siecią, choć połączenia przez przekaźnik działają. Z dowolną włączoną kartą z adresem komunikat znika, a ruch dalej idzie przez przekaźnik.
- **„Zaloguj się” oddaje adres bibliotece GLib**, a ta szuka programu do linków `https` w plikach `.desktop`. W adresie jest miejsce powrotu:
  `http://127.0.0.1:4381/login`. Tam Spotify czeka na odpowiedź strony, na swoim komputerze, czyli w swojej strefie.
- Strefy się nie widzą, więc strona otwarta w Przeglądarce K1 nie ma jak oddać tej odpowiedzi.

## Decyzja
1. **Karta bez drogi na zewnątrz** (`k1siec`, `gosc/karta.c`): strefa aplikacji na silniku Chromium bez zgody na rozmowy dostaje kartę TUN z adresem
   i bez żadnej trasy. Nic przez nią nie wychodzi; ruch idzie przez przekaźnik. Strefa z rozmowami ma już `k1udp`.
2. **Linki Spotify otwiera Firefox w strefie Spotify.** Nadzorca daje VMM-owi tej strefy trzeci obraz tylko do odczytu: warstwę przeglądarki z miejsca
   A/B tej wersji K1, tę samą, z której działa Przeglądarka. Leży pod warstwą aplikacji, więc plik obecny w obu jest ten z warstwy aplikacji.
   Które strefy ją dostają, mówi `k1_strefa_z_przegladarka()`; na razie tylko Spotify.
3. **Droga linku**: `otworz-link` (program do linków dla GLib i jako `xdg-open`) → kolejka `/run/k1/link` → `gosc/linki.c` → Firefox. Otwiera się tylko
   `https`, z adresem do 3900 znaków ASCII. Adres nigdy nie trafia do logu.
4. **Osobny użytkownik** (1001): procesy Spotify nie sięgną do pamięci ani plików tej przeglądarki, więc hasło zostaje poza nimi.
5. **Nic po niej nie zostaje**: profil jest w pamięci strefy i znika z oknem. Rysuje procesorem, bo węzły karty należą do aplikacji.
6. **Zamyka się sama** 4 s po tym, jak ktoś połączył się z portem, na którym aplikacja czeka na odpowiedź, albo gdy użytkownik zamknie kartę. Naraz działa jedna.
7. `127.0.0.1` tej przeglądarki to sama strefa. W Przeglądarce K1 zostaje, jak było: adresy lokalne idą przez przekaźnik, a K1 ich odmawia (D3).

## Rozważone
- **Chromium albo Firefox w warstwie Spotify**: ok. 100 MB do pobrania i drugi egzemplarz przeglądarki do pilnowania. Poprawki bezpieczeństwa przychodziłyby
  osobno od Przeglądarki. Warstwa z miejsca A/B jest już na dysku i zawsze w wersji tego K1.
- **Okno z silnika Spotify (`libcef`)**: jego interfejs zmienia się z każdą wersją, a Google nie pozwala logować się w takich oknach.
- **Przeglądarka K1 z drogą powrotną między strefami**: wyłom w tym, że strefy się nie widzą, dla jednej aplikacji.
- **Tylko kod QR**: działa, ale wymaga telefonu z zalogowanym Spotify.
- **Linki Discorda**: nie wracają na 127.0.0.1, więc lepszym miejscem jest Przeglądarka K1, za zgodą użytkownika. Osobny punkt planu.

## Skutki
- Drzwi w jedną stronę: brak. Warstwa Spotify w Sklepie się nie zmienia, a starsza K1 po prostu nie daje trzeciego obrazu.
- Bez warstwy przeglądarki (nieczytelna, inny nośnik) Spotify działa, tylko linki nic nie otwierają.
- Krzyżyk w ramce okna zamyka całą strefę, także gdy na wierzchu jest przeglądarka.
- Hasło wpisuje się w strefie, w której działa zamknięty program (R150).
- Kompozytor strefy przyjmuje 64 klientów zamiast 8: każdy proces Firefoksa i Chromium jest osobnym klientem Waylanda.
- Testy: `test_linki`, `scripts/test-spotify.sh`, prawdziwy Spotify na stanowisku. Całe logowanie z kontem sprawdza właściciel.
