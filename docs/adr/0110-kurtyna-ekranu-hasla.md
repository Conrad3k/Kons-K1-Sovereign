# 0110. Kurtyna: ekran hasła, który płynnie przychodzi i odchodzi

- Status: Przyjęty; wdrażany w 0.29.0
- Data: 2026-12-23
- Dotyczy: ADR 0017 (hasło), ADR 0089 (skala), ADR 0098 (start bez wyścigów), ADR 0109 (uśpienie); #113

## Kontekst
Ekran hasła pojawiał się i znikał jednym skokiem, zawsze na tej samej tapecie, a pulpit rysował się po nim na oczach użytkownika,
kawałek po kawałku. Tapetę ekranu hasła rysowały dwa programy naraz (`ekran` i `logowanie`), żeby między nimi nic nie mignęło.
Uśpienie (ADR 0109) dodało drugą sytuację: ekran hasła nad działającą sesją, której nie wolno pokazać nawet na jedną klatkę.

## Decyzja
1. **Tło i ruch należą do kompozytora.** `ekran` ma kurtynę (`kurtyna.c`): tapetę pod nocnym cieniem nad wszystkimi oknami. `logowanie`
   rysuje sam panel (zegar, pole hasła, przyciski) na przezroczystym tle. Jedna rzecz ma jednego właściciela, a ekran wie, kiedy pulpit
   jest gotowy.
2. **Tapeta losowa z pięciu wbudowanych**, przy każdym starcie i przy każdej blokadzie inna niż poprzednia. Jaśniejsze dostają głębszy
   cień, więc kremowe napisy czyta się tak samo na każdej. Zdjęcia użytkownika kurtyna nie pokazuje: przed hasłem jest zaszyfrowane.
3. **Trzy ruchy, każdy krótki:** start z ciemności (0,4 s) i panel, który podnosi się o 14 px (0,35 s); po dobrym haśle panel znika
   (0,2 s), a kurtyna **czeka, aż pulpit będzie cały**, i dopiero wtedy go odsłania (0,45 s). Najdalej po 8 s odsłania to, co jest.
4. **Pod kurtyną nic się nie rysuje:** dopóki zasłania całkiem, ekran nie składa pulpitu, a strefy dostają „zasłonięte” i nie rysują klatek.
   Gdy nic się nie rusza, ekran nie rysuje niczego — jak dotąd.
5. **Zasłonięte znaczy niedostępne.** Dopóki sesja jest zablokowana, klawisze i kliknięcia dostaje tylko ekran hasła, a gdy go nie ma —
   nikt. Opis ekranu dla testów też nie zna okien pod kurtyną.
6. **Bez hasła nic się nie zmienia:** pulpit wstaje od razu, bez kurtyny.

## Konsekwencje
- Testy z opisem ekranu (`K1_UST_OPIS`) widzą każdą zmianę od razu, bez ruchu — zrzuty są powtarzalne.
- Ekran potrzebuje pamięci na jeszcze jeden obraz, tylko póki kurtyna wisi (limit klatki 216 MiB).
- Drzwi w jedną stronę: brak.
