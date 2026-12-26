# 0118. Muzyka ponad 48 kHz: karta gra w częstotliwości pliku

- Status: Przyjęty; wdrożony w 0.30.0
- Data: 2026-12-25
- Dotyczy: ADR 0054 (p. 3), ADR 0055 (p. 7) i ADR 0084 (p. 5–6) — zmienia je; prośba właściciela z 2026-12-25 („granie ponad 48 kHz bez
  przeliczania”)

## Kontekst
Cały tor dźwięku K1 liczy przy 48 kHz. Plik 96 kHz dekoder muzyki zmieniał więc na 48 kHz, zanim zobaczyła go usługa dźwięku. Jest bardzo
dobry filtr, ale to nadal inne próbki niż w pliku. ADR 0084 zostawił granie wprost na osobną decyzję.

## Decyzja
1. **Częstotliwość karty idzie za utworem z Muzyki.** Dekoder daje próbki w częstotliwości pliku, gdy to 48, 88,2, 96, 176,4 albo 192 kHz
   (tabela `K1_DZW_CZESTOTLIWOSCI`), a usługa ustawia tak kartę. Próbki idą wtedy do karty jedna do jednej: zostaje tylko głośność i zapis
   w formacie karty, jak dotąd przy 48 kHz.
2. **Tylko w słuchawkach na kablu.** Wzmacniacze głośników w laptopach bywają zrobione wyłącznie na 48 kHz (sterownik Cirrus CS35L41 w jądrze
   ma tę częstotliwość na stałe), a karta przyjęłaby wyższą bez błędu. Głośniki laptopa nic by na niej nie zyskały, więc zostają przy 48 kHz.
3. **Tylko z płaskim korektorem i wyłączonym Kons Spatial Audio.** Oba liczą przy 48 kHz, a włączone i tak zmieniają każdą próbkę. K1 nie
   wyłącza ich sam: to wybór użytkownika, a Muzyka mówi, co stoi na przeszkodzie.
4. **Karta odmawia — połowa.** Gdy karta nie gra w 192 kHz, a gra w 96 kHz, utwór gra w 96 kHz; gdy w żadnej z nich, w 48 kHz. Odmowę usługa
   pamięta do końca pracy.
5. **Reszta dźwięków idzie za kartą.** Strumień o innej częstotliwości niż karta (sesja, próba dźwięku, albo sam utwór przy 48 kHz) usługa
   przelicza tym samym filtrem, który ma dekoder muzyki (`src/wspolne/k1_przelicz.c`), okres po okresie.
6. **Prawo do własnej częstotliwości ma tylko Muzyka** (kolumna `wysoka` w `K1_DZW_KLIENCI`). Inny klient, który o nią poprosi, traci kanał.
   Strefy dalej grają 48 kHz: kartę przestawia tylko program K1, nie gość.
7. **Muzyka mówi, jak gra.** Przy utworze jest „96 kHz” albo „96 → 48 kHz”, a po wskazaniu jakości powód: głośniki, korektor i Kons Spatial
   Audio, karta albo za długi plik.
8. **Długie utwory gra się w 48 kHz.** Próbki całego utworu są w pamięci, a limit klatki dekodera zostaje (ADR 0084). Mieści się w nim 20 minut
   przy 48 kHz, 10 minut przy 96 kHz i 5 minut przy 192 kHz; dłuższy utwór dekoder zmienia na niższą częstotliwość z tej samej rodziny.
9. **44,1 kHz bez zmian**: filtr do 48 kHz. Karty w laptopach grają 44,1 kHz, ale przełączanie dla każdego zwykłego pliku i przeliczanie
   wszystkich sesji nie daje niczego, co słychać.

## Odrzucone
- Tryb wyłączny (gra tylko Muzyka, reszta milczy): rozmowa w sesji zniknęłaby bez śladu.
- Korektor i scena w każdej częstotliwości: osobne filtry dla pięciu częstotliwości i cztery razy więcej liczenia, a wynik i tak nie jest
  tym, co w pliku.
- Pytanie karty tylko o to, co przyjmie: karta z punktu 2 przyjmuje 96 kHz, a wzmacniacz za nią już nie.

## Konsekwencje
- Po przerwie w dźwięku (karta nie dostała okresu na czas) usługa zapisuje ten sam okres jeszcze raz, zamiast go zgubić — przy muzyce
  „próbka w próbkę” musi się to zgadzać także wtedy.
- Zmiana częstotliwości zatrzymuje kartę i traci to, co czekało w jej buforze (najwyżej 85 ms) — słychać to przy podłączeniu słuchawek
  w trakcie utworu, nie między utworami.
- W QEMU karta nie ma gniazda słuchawek, więc program testowy „podłącza” je komunikatem `DZWIEK_TEST`. Usługa przyjmuje go tylko od niego, a jego
  kanał istnieje tylko w obrazie testowym.
- Nic w skarbcu, na K1-EFI ani w ogłoszeniu się nie zmienia. Drzwi w jedną stronę: brak.
