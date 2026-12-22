# 0098. Start bez wyścigów: karta dźwiękowa brana dopiero gotowa, czekanie na zdarzenia zamiast na sekundy

- Status: Przyjęty; wdrożony w 0.26.0
- Data: 2026-12-22
- Dotyczy: ADR 0054 (usługa dźwięku, T1 i T3), ADR 0019 (etapy startu, zdarzenia jądra), ADR 0077 (dwie karty), ADR 0092
  (zapisy do sysfs); niezmienniki z `AGENTS.md` §4 bez zmian

## Kontekst
Na Zephyrusie G14 dźwięku czasem nie było po starcie, mimo dwóch wcześniejszych poprawek (0.24.2, 0.25.6). Właściciel poprosił
o analizę całej sekwencji startu, nie tylko tego laptopa. W źródłach jądra 7.3.10 i w kodzie K1 widać przyczynę:
1. jądro włącza każdy kodek HD Audio **wyciszony**, z głośnością zero (`sound/hda/common/codec.c`, `__snd_hda_add_vmaster`);
   włączyć go można tylko przez kontrolki karty (`controlC<k>`);
2. kontrolki są **ostatnim** węzłem karty, który jądro dodaje (`include/sound/core.h`, `SNDRV_DEV_CONTROL`); węzeł odtwarzania
   (`pcmC<k>D0p`) jest o chwilę wcześniej i już się otwiera — w QEMU ta chwila trwa 3–5 ms;
3. nadzorca budził się na zdarzenie jądra o węźle odtwarzania i brał kartę od razu. Brak kontrolek uznawał za kartę „z własną
   głośnością”, a później wysyłał już tylko węzły odtwarzania. Usługa grała wtedy w wyciszoną kartę do następnego startu.

To, czy K1 trafił w tę chwilę, zależało od tego, co jeszcze działo się przy starcie — stąd „czasem”. Przegląd reszty startu
znalazł pokrewne miejsca: stałe sekundy zamiast stanu, zdarzenia jądra słuchane dopiero po starcie usług, pętle czekania,
w których nadzorca stoi, i kontroler dźwięku, którego kodek raz nie odpowiedział, zostawiony bez karty do następnego startu.

## Decyzja
### Dźwięk
1. **Karta jest gotowa, gdy ma kontrolki** (`k1_dzwiek_gotowe`). Usługa dostaje kontrolki i węzeł odtwarzania razem albo nic;
   węzeł, który się nie otworzył, idzie do ponowienia, a nie do obejścia.
2. **Kontrolki zawsze otwarte i zapisywane przy każdym obudzeniu karty.** Zapis wartości, która już tam jest, nic nie kosztuje,
   a karta nigdy nie zostaje wyciszona po jednym nieudanym zapisie. Błąd na kontrolkach mówi, że karta zniknęła: usługa zamyka
   wszystkie jej węzły (jądro czeka na to z odłączeniem sterownika).
3. **Karta, która zniknęła i wróciła, to nowa karta** — poznaje ją węzeł kontrolek utworzony od nowa. Usługa dźwięku startuje
   z nią jeszcze raz.
4. **Sen kodeka sprawdzany, nie zgadywany.** `DZWIEK_OBUDZ` ma pole a = 1: „dopiero gdy kodek zasnął”. Nadzorca czyta stan
   kodeka z sysfs (`power/runtime_status`) co 50 ms, najwyżej 3 s; stałe 1,5 s znika.
5. **Kontroler, który milczy, dostaje drugą szansę** — ten sam ratunek co karta sieciowa (`karta_ratunek.c`, tabela rodzajów
   kart): 10 s po starcie sterownik uruchamia kartę od nowa, a gdy to nie pomoże, karta schodzi z magistrali i wraca. Dotyczy
   kontrolera komputera, nie kart graficznych (dźwięk monitora).
6. **Wyjście monitora i „brak karty”** — dopiero gdy żadna karta komputera nie jest już w drodze, a nie po 5 s od startu jądra.
7. **Węzły karty otwiera proces potomny** (`dziecko.c`): otwarcie budzi kodek, a zepsuty potrafi trzymać je minutami.
   Nadzorca nigdy na nie nie czeka.

### Kolejność startu
8. **Zdarzenia jądra nadzorca słucha przed pierwszym spojrzeniem na urządzenia**, więc nic, co pojawi się w trakcie, nie ginie.
9. **Kto czeka, tego budzi to, na co czeka** (`poczekaj`, `uslugi_obudz`): etap startu, działający ekran, karta graficzna,
   pierwsza klawiatura. Czas jest tylko górną granicą. Nadzorca nie stoi już w pętli za kartą graficzną (do 5 s) ani za
   urządzeniami wejścia (do 2 s).
10. **Ekran wita nowego klienta, gdy zna rozmiar obrazu** (`powitaj_nowych`): po zapisanych ustawieniach i ich trybie. Pulpit
    po haśle rysuje się raz, w zapisanej rozdzielczości; wcześniej najpierw w starej, a to, co już wysłał, ekran odrzucał.
11. **Karta graficzna bez ekranu** wchodzi w grę dopiero po 1,5 s: na laptopie z dwiema kartami ta z ekranem może jeszcze
    startować.
12. Kto na co czeka i co się dzieje, gdy się nie doczeka, spisuje jedna tabela: `docs/ARCHITEKTURA.md`, „Kto na co czeka
    przy starcie”. Nowe czekanie przy starcie to nowy wiersz tej tabeli.

## Rozważone
- Czekać z kartą stały czas od jej pojawienia się — odrzucone: to samo zgadywanie, tylko dłuższe.
- Wysyłać kontrolki później, osobno — odrzucone: usługa musiałaby grać w stanie „może wyciszona”; dwa węzły razem są prostsze.
- Podmiana karty w działającej usłudze zamiast jej restartu — odrzucone: restart jest jedną drogą dla każdej zmiany karty,
  klienci i tak umieją dostać nowy kanał, a głośność pamięta pulpit.

## Skutki
- `scripts/test-karta-dzwieku.sh` odłącza i podłącza sterownik karty dziesięć razy i czyta z karty, czy gra. Stary kod
  zostawiał ją wyciszoną za każdym razem, gdy wracała do działającej usługi (6 z 6).
- Pierwszy dźwięk po zmianie w gnieździe wraca, gdy kodek naprawdę zasnął — zwykle po ok. 1,2–1,5 s, jak dotąd.
- Laptop, którego kodek nie odpowiada wcale, mówi „brak karty dźwiękowej” po ok. pół minuty zamiast po 5 s.
- Potwierdzenie na Zephyrusie — właściciel: kilka zimnych startów pod rząd.
