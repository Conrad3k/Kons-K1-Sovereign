# Aplikacje: Pliki (UID 206) i Podgląd (UID 208)

Pliki K1 to **jedyny węzeł plików** (ADR 0027): oryginał zawsze leży w Plikach, a aplikacje i strefy dostają pojedyncze pliki albo kopie,
zawsze po geście użytkownika. Same pliki trzyma skarbiec (`skarbiec.md`). Wspólne zasady aplikacji: `aplikacje.md`.

## Pliki
**Układ:** z lewej stałe foldery (Pulpit, Dokumenty, Obrazy, Muzyka, Wideo, Pobrane), Kosz i włożone pendrive'y pod swoimi nazwami; w środku
ścieżka i lista (foldery, potem pliki po nazwie); z prawej szczegóły zaznaczonego. Przyciski, które wymagają zaznaczenia, i szczegóły
pojawiają się dopiero przy zaznaczeniu (tabela `PRZYCISKI`). Mało miejsca (poniżej 10 %) i wynik każdego działania mówi stopka.

- **Szczegóły:** nazwa, typ rozpoznany z zawartości, rozmiar, daty, pochodzenie („utworzony w K1”, „z pendrive'a”, „z przeglądarki ·
  Ogólna”), w Koszu — za ile dni zniknie. Plik tekstowy ma początek treści, zdjęcie — miniaturę od dekodera i „Ustaw jako tapetę”,
  dokument biurowy — miniaturę, jeśli program zapisał w nim podgląd (ADR 0117), a inaczej ikonę.
- **Otwieranie:** podwójne kliknięcie otwiera plik w domyślnym programie jego typu: w aplikacji K1 (`DOK_OTWORZ`: dostaje ten jeden
  plik) albo w programie strefy (`DOK_DO_STREFY`, ADR 0104: strefa dostaje kopię, a zapis wraca do oryginału). Co otwiera programy stref,
  mówi tabela `K1_OTWIERANIE_STREF`; niezainstalowany się nie liczy. Typ bez programu — zdanie w stopce, nigdy cisza; gdy program
  jest w Sklepie, zdanie mówi który.
- **Menu pod prawym przyciskiem** (`menu.c`, `k1_menu` — to samo co na pulpicie): „Otwórz”, „Otwórz za pomocą ›” (aplikacje K1, programy ze
  Sklepu, „Zawsze otwieraj tą aplikacją”, sesje przeglądarki), „Wyślij do” (kopia do sesji albo aplikacji ze Sklepu), „Zmień nazwę”, „Usuń”; w Koszu
  „Przywróć” i „Usuń na zawsze”; na pendrivie „Otwórz”, „Otwórz za pomocą ›”, „Wyślij do”, „Importuj”, a gdy da się na nim
  pisać, też „Zmień nazwę” i „Usuń”. Pliki i foldery K1 mają „Kopiuj na” z nazwą każdego pendrive'a, na którym da się pisać.
- **Zaznaczanie wielu** (`k1_zaznaczenie`): Ctrl+klik, Shift+klik, Ctrl+A; „Otwórz” i Enter otwierają do 8 plików, każdy w swoim
  programie; pozostałe przyciski i menu działają na wszystkie (`zbiorczo.c`: prośby
  do skarbca po jednej, na końcu jedno zdanie, jak poszło).
- **Klawisze:** Enter, Backspace (w górę), F2, Delete, strzałki, Page Up, Page Down, Home, End, Esc.
- **Przywrócony plik**, którego folder jest w Koszu albo już nie istnieje, trafia do Dokumentów, a stopka to mówi.

### Przeciąganie (`przeciaganie.c`)
Decyduje **jedna tabela reguł** źródło × cel w przyborniku (`k1_przeciaganie`, ta sama na pulpicie), a znak przy kursorze mówi, co się
stanie:

| Skąd | Na folder | Na pendrive | Na Kosz | Na sesję przeglądarki |
|---|---|---|---|---|
| z folderu | przeniesienie; z Ctrl kopia plików (`kopia.c`) | kopia plików i folderów (`na_pendrive.c`) | do Kosza, z pytaniem przy wielu i pełnym folderze | kopia plików, najwyżej 8, bez folderów (`DOK_DO_STREFY`) |
| z Kosza | przywrócenie | — | — | — |
| z pendrive'a | import (kopia) | — | odmowa: „możesz tylko skopiować pliki do K1” | kopia plików, bez importu (`PENDRIVE_PLIK`) |

**Na okno aplikacji K1** (Notatki, Podgląd, Muzyka; ADR 0117) jeden plik: znak „Otwórz w oknie „Podgląd””, a po puszczeniu Pliki otwierają go w niej
jak z menu „Otwórz za pomocą”. Tak samo plik z pulpitu i z pendrive'a. Okno, które nie otwiera takich plików, mówi to przy kursorze.

Odmowa zawsze ma powód: stały folder, folder w samym sobie, ponad 8 poziomów, pendrive tylko do odczytu, brak miejsca. Zajęta nazwa —
„Zachowaj oba”, „Pomiń”, „Anuluj”. Między oknami i pulpitem prowadzi ekran (ADR 0052): pulpit mówi gdzie, przenoszą Pliki.

### Pendrive (`pendrive.c`, `import.c`, `na_pendrive.c`; ADR 0116)
Każdy włożony pendrive (do czterech) ma swoje miejsce z nazwą, którą nosi, a bez nazwy — z rozmiarem („Pendrive 32 GB”). Czyta go usługa
`czytnik` (`czytnik.md`), tylko do odczytu: FAT, exFAT i NTFS. **Podwójne kliknięcie otwiera plik wprost** w aplikacji K1 albo w programie
strefy, bez kopiowania do Plików (`PENDRIVE_PLIK`). „Importuj” i „Importuj wszystkie”: zdjęcia do Obrazów, reszta do Dokumentów, albo do folderu, na który upuszczono. Pliki do 4 GB idą kawałkami po 1 MiB prosto z czytnika do skarbca; Pliki
ich nie czytają. Folder do 16 384 elementów, do 32 folderów w głąb (głębiej — zdanie w stopce). Ponowny import pomija plik o tej samej nazwie, rozmiarze i czasie. Wyjęty w trakcie
pendrive — skarbiec usuwa zapisane kawałki.

**Zapis** (FAT16, FAT32, exFAT; robi go `pisarz`, `pisarz.md`): „Nowy folder” od razu z polem nazwy, „Zmień nazwę”, „Kopiuj na” i
przeciąganie z K1 (foldery z zawartością), „Usuń” zawsze z pytaniem, bo pendrive nie ma Kosza. Zajęta nazwa dostaje „ (2)”, nic nie jest
zastępowane. Stopka pokazuje postęp i „Przerwij”. Pendrive tylko do odczytu (NTFS, FAT12) mówi to przy ścieżce i nie ma tych przycisków.
**„Wysuń”** to ikona przy nazwie pendrive'a; w trakcie zapisu i importu nieaktywna.

### Kanały
| fd | Z kim | Co |
|---|---|---|
| 4 | skarbiec | `DOK_*`: prawa do wszystkich plików użytkownika i do niczego więcej |
| 5 | nadzorca, jednokierunkowo | `PLIKI_POKAZ`: a — plik albo folder, b — `K1_PLIKI_*` (Kosz, pole nowej nazwy) |
| 6 | nadzorca | `PENDRIVE`, `PENDRIVE_OTWORZ` → `PENDRIVE_KANAL` (czytnik, `PEN_*`), `PENDRIVE_PISZ` → `PENDRIVE_PISARZ` (pisarz, `PISZ_*`), `PENDRIVE_WYSUN`, `PENDRIVE_PLIK`, `DEKODER` → `DEKODER_KANAL` |

Listę ze skarbca okno sprawdza wpis po wpisie (`k1_dok_lista_czytaj`). Nazwy i treść nigdy nie trafiają do logu; w opisie ekranu wiersz
listy to „wiersz N”.

Moduły: `main.c` (okno), `wskaznik.c` (mysz i klawisze), `rysuj.c`, `przyciski.c`, `menu.c`, `przeciaganie.c`, `zbiorczo.c`, `kopia.c`,
`dane.c` (skarbiec i nadzorca), `pendrive.c`, `import.c`, `na_pendrive.c`, `obrazy.c` (miniatura i tapeta przez `k1_dekodowanie`).

## Podgląd
Zdjęcie w osobnym oknie 960 × 640 (ADR 0037), domyślna aplikacja rodziny „obrazy”: PNG, JPEG, GIF, BMP, WebP. Zdjęcie jest dopasowane do okna,
nigdy ponad 100 % (piksel zdjęcia na piksel ekranu).

- **Pasek na dole:** ‹ „3 z 27” › (kolejność jak w Plikach), − +, „Otwórz…”, „Obróć” (tylko widok, pliku nie zmienia), „Ustaw jako
  tapetę”, „Do Kosza”. W lewym górnym rogu nazwa, wymiary, rozmiar, data i pochodzenie.
- **Klawisze:** ← →, Home, End, + −, 0 (dopasuj), R (obrót), Delete (do Kosza bez pytania, potem następne), Ctrl+O.
- **Co widzi:** tylko zdjęcia folderów, z których użytkownik coś w nim otworzył (`Z_OBRAZY_FOLDERU`) — odczyt i Kosz. Zdjęcie otwarte wprost
  z pendrive'a (`k1_zrodlo`, ADR 0116): zdjęcia jego folderu na pendrivie, tylko odczyt, „Do Kosza” wyszarzone.
- **Nie dekoduje sam:** robi to `dekoder` w osobnej klatce (`dekoder.md`), obraz najwyżej 1600 × 1600. Gdy powiększony widok
  się zatrzyma, dochodzi sam widoczny fragment w pikselach zdjęcia (`fragment.c`, ADR 0117). Czego nie da się pokazać
  (uszkodzone, ponad 100 Mpx, ponad 128 MB), o tym mówi zdanie.
- **Płynność** (`skala.c`, `widok.c`): w ruchu widok powstaje z najmniejszej wystarczającej kopii (zdjęcie, połowa, ćwiartka) szybkim
  próbkowaniem, a 0,12 s po ostatnim ruchu raz dokładnym filtrem. Animacja idzie za zegarem, nie za klatkami. Log „ruch: klatek n
  w t ms, najdłuższa x ms, ostra y ms”; pomiar na hoście: `make build/obj/pomiar_podgladu`.
- **Kanały:** fd 4 — skarbiec (`DOK_SPIS`, `DOK_CZYTAJ`, `DOK_KOSZ`, `DOK_WYBIERZ`), fd 5 — `PLIK_OTWORZ` i `PLIK_PENDRIVE` od nadzorcy, fd 6 — `DEKODER` →
  `DEKODER_KANAL`. Tapeta: `TAPETA_ZDJECIE` do ekranu, memfd od dekodera bez czytania.

Moduły: `main.c` (okno, pasek), `dane.c` (skarbiec), `obraz.c` (dekoder, tapeta), `widok.c`, `kolejnosc.c`, `skala.c`, `fragment.c` (czyste, z
testami).

## Testy
| Test | Co |
|---|---|
| `test_przeciaganie`, `test_menu` | każda para tabeli reguł, pytania i odmowy, zaznaczanie 16 384 elementów, wiersze menu każdego typu i miejsca |
| `test_podglad` | kolejność, wybór kopii, próbkowanie, wycinek za brzegiem, fragment zdjęcia w każdym obrocie |
| `test_dokumenty`, `fuzz_dokument` | prawa Plików i Podglądu w skarbcu, lista |
| `test-m4.sh`, `test-pliki.sh` | foldery, nazwy, Kosz, otwieranie, przeciąganie, pliki po ponownym starcie |
| `test-pendrive-otwieranie.sh` | trzy pendrive'y naraz (FAT32, exFAT, NTFS), pliki wprost w Notatkach, Podglądzie i Muzyce, wyjęcie w trakcie |
| `test-pendrive-zapis.sh` | nowy folder, kopiowanie z menu i przeciągnięciem, usuwanie z pytaniem, odmowy, „Wysuń”, wyjęcie w trakcie |
| `test-dokumenty.sh` | miniatury dokumentów, teksty w starych kodowaniach i 300 KB, ostry fragment zdjęcia, pliki upuszczone na okna |
| `test-pendrive.sh` | import, pominięcia, odmowy, Podgląd od dwukliku do tapety, 20 × „+” i „−” bez czekania |
