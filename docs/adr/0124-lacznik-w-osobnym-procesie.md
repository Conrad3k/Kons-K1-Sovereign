# 0124. Łącznik sieci stref w osobnym procesie

- Status: Przyjęty; wdrożony w 0.31.0
- Data: 2026-12-26
- Dotyczy: ADR 0043 (łącznik w VMM), 0066 (zgody wiersza strefy), 0071 (UDP); RYZYKA R84; prośba właściciela

## Kontekst
Strona w strefie zaczyna każde połączenie prośbą SOCKS5, a nazwę strony trzeba zamienić na adres przez DNS. Do 0.30.3 oba teksty czytał VMM:
proces, który trzyma pamięć strefy, KVM, jej dysk i okno. Prośbę pisze strefa, a odpowiedź DNS może podrobić każdy w sieci domowej. Błąd w tych
czytnikach byłby od razu błędem VMM-a. Właściciel poprosił o osobny proces pod jednym warunkiem: przeglądanie nie może zwolnić.

## Decyzja
1. **Osobny proces czyta, VMM przenosi.** `lacznik` (jeden na strefę, UID 600 + numer) rozbiera powitanie, prośbę i odpowiedzi DNS i odpowiada
   adresem i portem. Bajty stron idą dalej przez VMM, tą samą drogą co dotąd, więc szybkość pobierania się nie zmienia.
2. **VMM nie zagląda w bajty.** Kopiuje pierwszych najwyżej 512 bajtów połączenia do okna wspólnej pamięci i czeka na odpowiedź z numerem pytania.
   Odpowiedź sprawdza pole po polu i względem stanu połączenia. Spóźniona, o cudzym połączeniu albo niepasująca nic nie otwiera.
3. **Gniazda dalej otwiera tylko nadzorca** po zasadzie D3. Łącznik dostaje jedno: do serwera DNS. VMM trzyma jego kopię dla następnego łącznika,
   ale nigdy z niej nie czyta.
4. **Łącznik startuje na prośbę VMM-a** (`STREFA_POLACZ`, `K1_STREFA_LACZNIK`) i kończy się razem z nim. Po awarii VMM prosi o nowy przy
   następnym połączeniu, nadzorca daje go najwyżej raz na 2 s. Połączenia, które już działają, trwają.
5. **Nowe gniazdo DNS, gdy stare milczy.** Gniazdo pamięta adres komputera z chwili otwarcia. Gdy laptop przejdzie do innej sieci, łącznik po
   dwóch pytaniach bez odpowiedzi (albo od razu, gdy jądro odmówi wysłania) prosi o nowe. Wcześniej otwarta sesja nie znajdowała już żadnej
   strony, dopóki użytkownik jej nie zamknął.

## Pomiar
Runda VMM → łącznik → VMM z prawdziwym kodem obu stron: mediana 4,3 µs, 99 % poniżej 8 µs. Nowe połączenie to dwie rundy, samo zapytanie DNS
trwa milisekundy. Po połączeniu łącznik nie bierze udziału.

`test-most.sh` na tym samym komputerze (emulacja), dwa przebiegi z łącznikiem w VMM-ie i dwa z osobnym: jedno połączenie 3,2–3,5 i 3,6–3,7 MiB/s,
echo 2,6–2,7 i 2,6–3,2 MiB/s, 48 połączeń naraz 2,4–2,7 i 2,3–2,4 MiB/s. Różnice mieszczą się w rozrzucie przebiegów.

## Odrzucone
- Cały ruch przez osobny proces: każdy bajt kopiowany dwa razy więcej i dwa przełączenia procesów na porcję.
- Jeden łącznik dla wszystkich stref: przejęty przez jedną sesję widziałby, z czym łączą się pozostałe.
- Ramki UDP rozmów w łączniku: mają stały, krótki nagłówek, a każdy datagram musiałby czekać na drugi proces.

## Konsekwencje
- Przejęty łącznik może poprosić o inny adres (to samo może sama strefa) i zobaczyć nazwy stron swojej sesji. Nie ma pamięci strefy, dysku, okna,
  innych sesji ani żadnego gniazda poza DNS.
- Każda strefa z siecią ma jeden mały proces więcej (limit 8 MiB). W Zasobach nazywa się „Łącznik sieci”.
- Numery profili i UID-ów istniejących części zostają; łączniki stoją na końcu.
