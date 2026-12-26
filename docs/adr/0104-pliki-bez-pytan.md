# 0104. Pliki bez pytań: zapis w oryginale, pobrane od razu, programy stref przy każdym pliku

- Status: Przyjęty; wdrożony w 0.28.5
- Data: 2026-12-22
- Dotyczy: ADR 0027 pkt 2 i 5 (zgoda, „Otwórz w…”) — korekta; ADR 0052 pkt 3 i 10 (okienko pobrania, zapis zmian) — korekta;
  ADR 0030 (otwieranie plików), ADR 0029 (pliki w skarbcu), ADR 0066 i 0094 (Sklep)

## Kontekst
Droga plików z 0.11 jest szczelna, ale pyta przy każdym kroku. Przy przeglądarce to działa; przy edytorze już nie: każdy Ctrl+S to
okienko i kolejna wersja w Koszu, a K1 nie wie nawet, że `.docx` to dokument. Właściciel chce, żeby plik był po prostu jeden —
w Plikach i w programie — i zdecydował: Ctrl+S zapisuje w oryginale, pobrane trafiają do Pobranych od razu.

## Decyzja
1. **Zgodą jest gest, który już był.** Użytkownik otworzył plik z Plików w programie strefy — to zgoda na zapis tego jednego pliku,
   póki sesja jest otwarta. Strefa nadal nie widzi Plików, dostaje kopię, a nadzorca przyjmuje z powrotem tylko plik, który sam
   wysłał, i tylko pod jego numerem.
2. **Zapis w oryginale bez pytania.** Pierwszy zapis w sesji odkłada wersję sprzed otwarcia do Kosza (30 dni), następne podmieniają
   treść bez śladu w Koszu. Gdy oryginał zmienił się w międzyczasie w K1 albo go nie ma, K1 zapisuje osobny plik i mówi o tym.
3. **Pobrane od razu.** Plik, który skończył się pobierać do 10 minut po kliknięciu albo klawiszu w oknie tej strefy, idzie prosto
   do Pobranych, a K1 pokazuje krótką wiadomość z „Otwórz w…” i „Pokaż”. Bez gestu (strona zaczęła sama), w sesji, która zapomina
   (Prywatna), i przy wyłączonym przełączniku „Pobrane od razu w Plikach” K1 pyta jak dotąd. Gest liczy ekran K1, nie strefa.
4. **Program strefy przy każdym pliku.** Tabela `K1_OTWIERANIE_STREF` mówi, jakie rodzaje plików program otwiera; „Wyślij do” i „Otwórz za
   pomocą” pokazują każdą zainstalowaną aplikację, a dla typu można wybrać program strefy jako domyślny. Dwuklik otwiera wtedy
   program z plikiem. Gdy programu nie ma w Sklepie na dysku, K1 bierze następny z tabeli.
5. **Typ z zawartości.** Skarbiec rozpoznaje dokumenty, arkusze, prezentacje, filmy i archiwa z pierwszych bajtów, nie z nazwy.
   Pliki zapisane wcześniej jako „Archiwum ZIP” albo nieznane rozpoznaje jeszcze raz przy otwarciu magazynu, po trochu.
6. **Przycisk „Pliki” na pasku okna strefy** (szkic A): rysuje go ekran, panel — powłoka. Mówi, co zapisane, co zostało tylko
   w programie, i dodaje plik z Plików. Strefa nie wpływa na jego treść inaczej niż liczbą i nazwami plików sprawdzonymi przez K1.

## Konsekwencje
- Złośliwa strona może najwyżej dołożyć plik do Pobranych, gdy użytkownik akurat klika w jej okno; nie nadpisze niczego (nowa nazwa),
  a plik ma pochodzenie i nie da się go uruchomić. Limity z ADR 0052 (4 naraz, 4 GiB) zostają.
- Program strefy może zepsuć treść pliku, który użytkownik w nim otworzył — wersja sprzed otwarcia jest w Koszu.
- Drzwi w jedną stronę: brak. Starsza K1 czyta nieznany typ jako „Plik”, a nieznany wybór programu domyślnego pomija.
