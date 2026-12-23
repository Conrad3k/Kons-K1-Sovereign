# 0107. Każdy plik w swoim programie: formaty LibreOffice, pytanie przy instalacji, plik od startu sesji

- Status: Przyjęty; wdrożony w 0.28.7
- Data: 2026-12-23
- Dotyczy: ADR 0104 pkt 4 i 5 (programy stref, typ z zawartości) — uzupełnienie; ADR 0030 (otwieranie plików), ADR 0066 (Sklep)

## Kontekst
Właściciel sprawdził 0.28.6 i zgłosił trzy rzeczy. PDF-a nie da się otworzyć w LibreOffice, choć program to umie, a tak samo jest
z wieloma innymi formatami. PDF ustawiony na przeglądarkę ginie, gdy przeglądarka była zamknięta. Przy instalacji LibreOffice K1
powinien zapytać, czy ma on otwierać PDF-y i inne pliki, które dziś otwiera coś innego.

## Decyzja
1. **Program strefy ma w tabeli wszystko, co naprawdę otwiera.** `K1_OTWIERANIE_STREF` powstało z prób prawdziwych programów, nie z ich
   opisów: każdy format otwarty na stanowisku w Firefoksie i LibreOffice. Kolejność mówi, co jest domyślne: PDF, SVG i HTML
   zostają przy przeglądarce, zdjęcia przy Podglądzie, tekst przy Notatkach; LibreOffice można wybrać dla każdego z nich.
2. **Nowe typy (29–42)** i rodzina „rysunki”. Format, którego K1 nie musi nazywać osobno (Visio, WordPerfect, szablony, stare arkusze),
   dostaje typ zbiorczy: „Dokument”, „Arkusz”, „Prezentacja” albo „Rysunek”. Rozpoznaje je zawartość, nigdy nazwa; pliki tekstowe
   (CSV, HTML, SVG) dopiero wtedy, gdy ich początek nie zostawia wątpliwości, inaczej zostają tekstem.
3. **Pytanie przed instalacją.** Sklep pyta „Co ma otwierać LibreOffice?”, gdy aplikacja otwiera pliki, które dziś otwiera inny program.
   Nic nie jest zaznaczone z góry; każdy wiersz mówi, co otwiera taki plik teraz. Pliki, których nikt inny nie otwiera, aplikacja
   dostaje bez pytania. Wybór to te same ustawienia co w Ustawieniach → Aplikacje, zapisane z chwilą „Zainstaluj”; dopóki programu nie ma
   na dysku, K1 bierze następny z tabeli. Dlatego ekran przyjmuje ustawienia otwierania także od Sklepu — tylko te.
4. **Plik jest argumentem pierwszego startu.** Gdy sesję otwiera plik, nadzorca mówi o tym VMM-owi, a gość czeka na plik
   i uruchamia program od razu z nim. Plik, który przyjdzie później, idzie do otwartego okna jak dotąd (przeglądarka — pasek adresu).
   Kilka plików naraz czeka w kolejce, żaden nie jest odrzucany.
5. **„Otwórz” dla kilku zaznaczonych** (do 8): każdy w swoim programie.

## Konsekwencje
- Wybór programu dla typów ponad 30 stoi w osobnym obiekcie skarbca (`K1_OB_USTAWIENIA_TYPY`). Starsza K1 go nie czyta i nie zmienia,
  a `K1U5` ma ten sam układ. Drzwi w jedną stronę: brak.
- Starsza K1 pokaże plik nowego typu jako „Plik”; po powrocie do nowszej typ wraca.
- Rozpoznawanie czyta więcej formatów w skarbcu, w klatce bez plików i sieci. Czyta tylko pierwszy kawałek treści, sprawdza każdą
  długość i ma fuzzing (`fuzz_dokument`).
- LibreOffice przy CSV pokazuje własne okno importu (kodowanie, separator). To dobre pytanie: K1 nie zna kodowania pliku.

## Odrzucone
- **LibreOffice jako domyślny od instalacji, bez pytania:** PDF w nim to edycja, a nie czytanie; do czytania lepsza jest przeglądarka.
- **Rozpoznawanie po końcówce nazwy:** strona mogłaby podać program jako dokument; zasada z ADR 0030 zostaje.
