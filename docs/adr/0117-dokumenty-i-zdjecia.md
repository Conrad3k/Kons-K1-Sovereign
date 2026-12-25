# 0117. Zdjęcia i dokumenty: ostry fragment, podgląd z pliku, stare kodowania, plik upuszczony na okno

- Status: Przyjęty; wdrażany w 0.30.0
- Data: 2026-12-25
- Dotyczy: ADR 0032 (dekoder), 0037 (Podgląd), 0030 (Notatki), 0052 (przeciąganie między oknami)

## Kontekst
Podgląd dostaje z dekodera zdjęcie do 1600 × 1600, więc przy dużym powiększeniu pokazuje rozmyte piksele, choć plik ma ich znacznie więcej.
Notatki otwierają tylko UTF-8 i 16 KB, a polskie teksty z dawnych programów są w Windows-1250 albo ISO 8859-2. Dokumenty w Plikach mają
tylko ikonę, chociaż wiele z nich ma w środku gotowy obrazek pierwszej strony. Pliku nie da się upuścić na okno aplikacji K1.

## Decyzja
1. **Fragment zdjęcia.** Gdy widok w Podglądzie stoi, a dopasowane zdjęcie nie ma już więcej pikseli, Podgląd prosi nowy dekoder o sam
   widoczny prostokąt (`DEK_CZESC` po `DEK_OBRAZ`, w pikselach zdjęcia po obrocie z aparatu). Dekoder działa jak dotąd: jeden plik, jedna
   odpowiedź, koniec, wynik nie większy niż wcześniej. Pamięć Podglądu rośnie o jeden taki obraz (limit 128 MiB).
2. **Podgląd zapisany w dokumencie.** Dla ODT, ODS, ODP, ODG, DOCX, XLSX i PPTX dekoder szuka w archiwum jednego pliku: `Thumbnails/thumbnail.png`
   albo `docProps/thumbnail.*`. Rozpakowuje go Wuffs, sprawdza sumę, a obrazek przechodzi zwykłą drogą zdjęcia. Samego dokumentu nikt
   nie czyta i nie rysuje. Bez takiego obrazka zostaje ikona.
3. **Kodowania tekstu.** Jedno miejsce (`k1_tekst_kod`) rozpoznaje UTF-8, UTF-16 ze znacznikiem, Windows-1250 i ISO 8859-2 z samych bajtów;
   używają go skarbiec, Pliki i Notatki. Notatki trzymają i zapisują tylko UTF-8: otwarcie niczego nie zmienia, a stopka mówi, że po zmianie
   plik będzie w UTF-8. Limit tekstu to 1 MiB; dłuższego Notatki nie otwierają.
4. **Upuszczenie na okno aplikacji K1** to „Otwórz za pomocą” tego okna. Źródło mówi ekranowi, które aplikacje otwierają plik (`PRZECIAGANIE_APL`,
   maska z `K1_TYPY`), ekran rysuje znak nad oknem i po puszczeniu odsyła źródłu numer aplikacji. Otwiera źródło, tą samą drogą co dwuklik,
   więc skarbiec i nadzorca nie mają nowej drogi do pliku. Jeden plik naraz.

## Odrzucone
- Rysowanie stron PDF-ów i Worda oraz klatek filmów: trzeba by do tego strefy z programem, która startuje przy samym zaznaczeniu pliku.
- Zdjęcie w pełnym rozmiarze w Podglądzie: 100 Mpx to 400 MB w procesie, który żyje tak długo jak okno.
- Zapis w starym kodowaniu: nowe litery mogą się w nim nie zmieścić, a tekst zapisany po części traci znaki po cichu.
- Kanał z ekranu do aplikacji, na którą upuszczono: ekran musiałby umieć dać dostęp do pliku.

## Konsekwencje
- Dekoder czyta archiwum ZIP. Czyta wrogie dane tak jak dotąd: w klatce, z jednym plikiem i bez niczego więcej (`fuzz_dekoder`).
- Tekst w Windows-1250 zaimportowany do Bety ma w skarbcu typ „tekst”. Starsza K1 taki plik pokaże ze znakami zapytania, ale niczego nie zepsuje.
  Drzwi w jedną stronę: brak.
