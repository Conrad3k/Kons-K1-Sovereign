# 0128. Powiadomienia: rysuje je K1, strefa daje tylko tekst

- Status: Przyjęty; wdrożony w 0.32.0; uzupełnienie (Discord) w 0.32.4
- Data: 2026-12-27
- Dotyczy: ADR 0024 (ramka strefy), 0042 (strefy), 0046 (aktualizacje przez sieć), 0052 (port plików), 0097 (zgody w wierszu strefy); RYZYKA R147,
  R148; prośba właściciela, wybrany „szkic C z pigułką”

## Kontekst
Właściciel poprosił o powiadomienia w prawym górnym rogu i ich sekcję w Ustawieniach: na początek nowa wersja K1 i strony z Przeglądarki. Dotąd
o nowej wersji mówiło okienko na środku pulpitu, a strona nie miała jak się odezwać. Tekst powiadomienia pisze strona, czyli ktoś obcy, a pokazuje
się nad wszystkimi oknami K1. Trzeba więc rozstrzygnąć, kto je rysuje, co strefa może powiedzieć i co po tym zostaje.

## Decyzja
1. **Rysuje wyłącznie pulpit (gui).** Strefa podaje tytuł i treść, nic więcej: bez obrazków, dźwięków, przycisków i wyglądu. Skąd jest powiadomienie,
   mówi K1 własnymi słowami i kropką w kolorze sesji. Przyciski „Zainstaluj” i „Później” ma tylko powiadomienie samego K1.
2. **Wygląd (szkic C).** Pod górnym paskiem, po prawej, stoi pigułka: ikona, kropka sesji, tytuł. Pod kursorem rozwija się w kartę z treścią i ×.
   Znika po 8 s, a pod kursorem czeka. Naraz są najwyżej trzy, najnowsza najniżej, więc nowa nie przesuwa tych, które ktoś właśnie klika.
3. **Dzwonek na górnym pasku** trzyma listę wszystkich, które przyszły i nie zostały zamknięte. W jego okienku jest „Wyczyść” i „Nie przeszkadzać”: wtedy
   powiadomienia czekają tylko pod dzwonkiem.
4. **Droga ze strefy.** Program → nasza biblioteka `libnotify.so.4` → agent → port plików → VMM → nadzorca → gui. Tekst ma jeden zapis (`k1_powiad`:
   tytuł do 120 bajtów, treść do 400, bez znaków sterujących, niewidocznych i odwracających kierunek). Sprawdza go VMM, nadzorca i jeszcze raz gui. Zły
   tekst zamyka port plików strefy jak każda zła ramka.
5. **O tym, czy wolno, decyduje K1**: zgoda w wierszu strefy (`K1_ZGODA_POWIADOMIENIA`), limit nadzorcy (8 naraz, potem jedno na 2 s), najwyżej 12 na
   liście z jednej strefy i przełączniki użytkownika. Strona musi mieć też zgodę użytkownika w samym Firefoksie. Czego K1 nie weźmie, o tym strefa od
   razu słyszy „zamknięte”.
6. **Bank i Prywatna mają je wyłączone, dopóki użytkownik ich nie włączy**: treść z banku nie może wyskoczyć na ekran, na który ktoś patrzy.
7. **Treść jest tylko w pamięci gui.** Nie trafia na dysk ani do logu. Znika z końcem K1, a powiadomienia sesji, która zapomina, także z jej końcem.
8. **Nic nie przerywa pełnego ekranu i nie stoi nad ekranem hasła.** Co wtedy przyjdzie, czeka pod dzwonkiem.

## Odrzucone
- **Prawdziwa libnotify z usługą D-Bus w strefie**: dwa kolejne programy i protokół o wiele szerszy niż tytuł z treścią. Nasza biblioteka ma 14 KiB i te
  funkcje, o które pyta Firefox.
- **Powiadomienia rysowane przez Firefoksa** w jego oknie: nie widać ich, gdy okno jest schowane, a strona decyduje o wyglądzie.
- **Lista zapisana w skarbcu**: treść od obcych zostawałaby na dysku.
- **Okienko nowej wersji na środku ekranu**: przerywało pracę. Zastąpiło je powiadomienie; kropka przy Start została.

## Ograniczenia
- Strona odzywa się tylko wtedy, gdy jej sesja jest otwarta: K1 nie trzyma w tle żadnej strefy.
- Powiadomienie nie mówi, z której jest strony, bo Firefox tego nie podaje; K1 pokazuje sesję.

## Skutki
- Komunikaty 354–357 i dwie ramki portu plików w każdą stronę. Dwa nowe ustawienia ekranu; starsze K1 ich nie zna i bierze domyślne, więc powrót do
  Głównej jest możliwy.
- Test udaje przeglądarkę strefą próbną (`test-powiadomienia.sh`), a prawdziwy Firefox rozmawia z naszą biblioteką na stanowisku.

## Uzupełnienie (0.32.4): Discord
Prośba właściciela 2026-12-27.
- **Ta sama droga, nic nowego w K1.** Discord (Electron) szuka `libnotify.so.4` jak Firefox, tylko pyta o więcej funkcji, a bez którejkolwiek nie
  pokazuje nic. Nasza biblioteka ma je teraz wszystkie; obrazek, ważność i czas pokazywania dalej pomija.
- **Nasza biblioteka leży w obrazie bazowym** (`/usr/lib/k1`), a `gosc` pokazuje Discordowi ten folder pierwszy (`LD_LIBRARY_PATH`): w warstwie Discorda pod
  zwykłą nazwą jest biblioteka z Debiana, która bez D-Bus nic nie zrobi. Firefox trafia do naszej dowiązaniem ze swojej warstwy.
- **Włączone od razu**, inaczej niż Bank i Prywatna: kto instaluje komunikator, chce wiedzieć o wiadomości, a Discord ma własny wybór, o czym mówi i czy
  pokazuje treść. Przełącznik jest w Ustawienia → Powiadomienia, gdy Discord jest zainstalowany.
- **Tylko gdy jest otwarty** (także zminimalizowany). Strefy w tle K1 nadal nie trzyma.
- Starsza K1 (0.32.0–0.32.3) nie zna przełącznika Discorda: gdy użytkownik go ruszył, bierze domyślne przełączniki sesji.
