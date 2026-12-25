# 0115. Gładzik: szczypanie, rozpęd, trzy palce

- Status: Przyjęty; wdrożony w 0.30.0
- Data: 2026-12-25
- Dotyczy: ADR 0006 (wejście), ADR 0008 (kanały ekranu), ADR 0042 (urządzenia strefy)

## Kontekst
Gładzik w K1 rusza wskaźnikiem, przewija i klika stuknięciem. Nowe laptopy uczą więcej: zbliżania dwoma palcami, przewijania, które
toczy się po puszczeniu, i gestów trzema palcami. Tego samego oczekuje strona w przeglądarce, a ona działa w strefie i gładzika nie widzi.

## Decyzja
1. **Palce rozpoznaje `wejscie`, a o skutku decyduje `ekran`.** `wejscie` mówi zawsze to samo (`K1_ZD_PALCE`, `K1_ZD_SZCZYPANIE`,
   `K1_ZD_GEST`) i dalej tylko wysyła. Ustawienia zna ekran, więc to on wybiera szybkość, kierunek i to, co jest wyłączone.
2. **Rozpęd liczy ekran**, jeden dla wszystkich okien: po puszczeniu palców okno dostaje coraz mniejsze `PRZEWIN`, jak od palców.
   Prędkość spada wykładniczo, więc droga po puszczeniu jest zawsze proporcjonalna do prędkości. Zatrzymuje go dotknięcie płyty,
   klawisz, przycisk, kółko i zmiana okna pod kursorem. Okna K1 i strefy nie muszą o nim wiedzieć.
3. **Szczypanie idzie do okna pod kursorem** (`SZCZYPANIE`: miejsce, faza, skala od początku). Okno, które nie umie powiększać, pomija je.
4. **Trzy palce są zawsze dla pulpitu** (`GEST`): w górę — wszystkie okna, w dół — pulpit i z powrotem, w bok — następne okno. Żadne okno ani
   strefa ich nie dostaje, tak jak Alt+Tab.
5. **Do strefy szczypanie wchodzi wirtualną myszą**: zdarzenie `EV_MSC`/`MSC_GESTURE` z fazą i skalą w jednej liczbie. Jądro strefy
   przekazuje je bez zmian, a kompozytor mówi programowi `zwp_pointer_gestures_v1`. Osobny ekran dotykowy albo gładzik w strefie
   oznaczałby palce i ich położenia za jej granicą — strefa dostaje tylko wynik.
6. **Jedno ustawienie** `K1_UST_GLADZIK` (szybkość i cztery wyłączniki) w nowym obiekcie skarbca `K1_OB_USTAWIENIA_RESZTA`.

## Konsekwencje
- Obiekt „K1U5” się nie zmienia; starsza K1 nowego obiektu nie czyta. Drzwi w jedną stronę: brak.
- Program w strefie, który nie zna protokołu gestów, zostaje przy Ctrl z kółkiem.
- QEMU nie udaje gładzika: rozpoznawanie palców sprawdzają testy na hoście, resztę drogi test w systemie, a odczucie właściciel na laptopie.
