# 0121. Klucz do danych znika z pamięci na czas snu

- Status: Przyjęty; wdrożony w 0.31.0
- Data: 2026-12-26
- Dotyczy: ADR 0015 (magazyn), 0017 (hasło), 0109 (uśpienie), 0114 (blokada); RYZYKA R142; prośba właściciela

## Kontekst
Uśpiony komputer trzyma pamięć pod prądem. Do 0.30.3 był w niej klucz do danych K1, także z hasłem i ekranem hasła po pobudce. Kto ukradł taki
laptop i umiał odczytać pamięć, omijał hasło i czytał cały dysk danych.

## Decyzja
1. **Z ustawionym hasłem klucz znika przed każdym snem.** Kolejność: blokada sesji → ekran gaśnie → aplikacje i strefy dokańczają zapisy →
   skarbiec wymazuje klucz i bufory z treścią → sen. Na zapisy jest co najmniej 1 s od blokady (Notatki zapisują po 0,8 s).
2. **Klucz wraca z hasłem.** Ekran hasła po pobudce nie sprawdza już tylko, czy hasło jest dobre: skarbiec odwija nim klucz z nagłówka magazynu, tak
   samo jak przy starcie komputera. Limit prób zostaje ten sam.
3. **Do tego czasu skarbiec odpowiada tylko ekranowi hasła.** Prośby innych czekają w ich kanałach i idą po kolei, gdy klucz wróci. Strefy dostają
   wiadomość `STREFA_KLUCZ`: przed snem zapisują dysk, a potem czekają bez limitu czasu, zamiast zgłosić programowi błąd dysku.
4. **Bez hasła nic się nie zmienia.** Klucz da się wtedy wyliczyć z samego dysku, więc ukrywanie go w pamięci niczego by nie dało.
5. **„Zablokuj” zostawia klucz.** Pod zablokowanym ekranem pracują sesje, pobierania i muzyka, a one zapisują.

## Odrzucone
- Klucz w TPM-ie albo w rejestrach procesora: nie każdy komputer ma TPM 2.0, a rejestry procesora w S3 też tracą zawartość.
- Szyfrowanie całej pamięci przed snem: kilka sekund czekania przy każdym śnie i pobudce.
- Zamykanie sesji przed snem: po pobudce nie byłoby okien, a o to właśnie chodzi w uśpieniu.

## Konsekwencje
- Kto odczyta pamięć uśpionego komputera, zobaczy to, co było otwarte: okna, strony w sesjach, treść otwartej notatki, nazwy plików, hasło do sieci
  Wi-Fi. Reszty danych na dysku nie odczyta.
- Programy w sesjach działają po pobudce pod ekranem hasła, ale gdy sięgną po dysk, czekają na hasło (muzyka z pamięci gra dalej).
- Wyłączenie z ekranu hasła po pobudce gubi to, co sesje próbowały zapisać od uśpienia. To, co było przed snem, jest na dysku.
- Sen z hasłem zaczyna się ok. 1 s później; ekran jest wtedy już ciemny.
- Drzwi w jedną stronę: brak. Format magazynu się nie zmienia.
