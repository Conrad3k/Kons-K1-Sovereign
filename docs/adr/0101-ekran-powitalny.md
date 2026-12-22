# 0101. Ekran powitalny przy starcie z pendrive'a

- Status: Przyjęty; wdrażany w 0.28.0
- Data: 2026-12-22
- Dotyczy: #114; ADR 0100 (języki), ADR 0091 (start z pendrive'a), ADR 0018 (Instalator)

## Kontekst
Kto włożył pendrive z K1, widział od razu pulpit i musiał sam znaleźć Instalator. Właściciel poprosił o ekran, który przy starcie
z pendrive'a pyta o język, motyw i o to, czy instalować K1, czy na razie używać go z pendrive'a — z lekkimi animacjami
i z Instalatorem w tym samym oknie.

## Decyzja
1. **Rysuje go powłoka (`gui`), nie nowy program.** Ma już całą warstwę pulpitu i ustawienia. Ekran to karta 640 × 520 na środku;
   póki trwa, nie ma pasków, ikon ani okienek, a klawisze idą do niej.
2. **Cztery kroki:** język (dwujęzyczny nagłówek, bo jeszcze nie wiadomo, kto patrzy), motyw (dwa podglądy pulpitu), sposób
   (zainstaluj / używaj z pendrive'a) i ostatnie zdanie: K1 można zainstalować w każdej chwili Instalatorem z menu Start.
   Wybór języka i motywu działa od razu, na całym ekranie.
3. **Instalator otwiera się dokładnie w miejscu karty**, jako zwykła aplikacja w swojej klatce: okno środkowe
   (`K1_POW_SRODEK`), którego nie da się przesunąć ani zminimalizować. Ekran pozwala na nie tylko Instalatorowi. Zamknięcie
   albo „Wróć” oddaje kartę z wyborem. Osobny „mały instalator” w powłoce złamałby zasadę jednego właściciela zapisu na dysk.
4. **Kiedy się pokazuje:** K1 wystartował z pendrive'a albo płyty i nośnik nie ma jeszcze żadnych danych (nowy skarbiec albo
   dane tylko w pamięci). Skąd wystartował, mówi `nadzorca` — on zna nośnik (`K1_KOM_POWITANIE`). Zapisany układ pulpitu jest
   znakiem, że ekran już był; płyta pyta przy każdym starcie, bo niczego nie pamięta.
5. **Animacje bez kosztu:** znak K1 z obrazu startu przesuwa się na kartę, która wchodzi pod nim (ok. sekundy, raz przy starcie), a kroki przechodzą w bok w 0,28 s;
   rysowane jest tylko miejsce karty. Gdy nic się nie rusza, ekran nie rysuje niczego.
6. **Wybór trafia na zainstalowany dysk:** język i motyw Instalator dostaje od nadzorcy i zapisuje w grubenv dysku, więc
   pierwszy start z dysku jest od razu taki, jak wybrano.

## Konsekwencje
- Testy, które klikają pulpit, startują z kopii testowej bez tego ekranu; pokazuje go dysk-znak `k1-test-powitanie`
  (`scripts/test-powitanie.sh`).
- Drzwi w jedną stronę: brak.
