**Polski** | [English](README.en.md)

# Kons K1 "Sovereign"
Stworzony na Jądrze Linuxa System Operacyjny typu "Open-Source", na licencji Apache 2.0. Spośród innych systemów bazujących na jądrze Linuxa wyróżnia się własną architekturą, uruchamiając aplikacje trzecie w izolowanych środowiskach, nie rezygnując przy tym z akceleracji GPU. 

K1 to pierwsze wydanie systemu Kons, objęte pełnym wsparciem aktualizacyjnym i będące obecnie w fazie aktywnego rozwoju (więcej niżej). 

## Co potrafi K1

- **Przeglądarka Firefox w izolacji** - działa we własnej mikro-maszynie wirtualnej, z osobnymi sesjami: Ogólną, Bankową i Prywatną. Strona, która przejmie przeglądarkę, nie widzi plików ani reszty systemu.
- **Sklep z aplikacjami** - LibreOffice oraz Discord, każda w swojej mikro-maszynie i tylko z dostępem, który Sklep pokazuje przed instalacją.
- **Wbudowane aplikacje** - Pliki, Notatki, Podgląd zdjęć, Muzyka (także Hi-Res Lossless), Zegar, Kalkulator, Zasoby i Ustawienia.
- **Szyfrowanie danych** - pliki, notatki i ustawienia są zaszyfrowane od pierwszego uruchomienia. Hasło ustawia się wyłącznie na ekranie zabezpieczeń (Ctrl+Alt+Del), którego żadna strona nie podrobi.
- **Usypianie** - z menu Start, zamknięciem pokrywy albo przyciskiem zasilania. K1 nic nie robi w tle podczas snu, pilnuje baterii i wyłącza komputer, zanim ta się rozładuje. 
- **Dźwięk** - osobna głośność każdej sesji, korektor, dźwięk przestrzenny Kons Spatial Audio oraz mikrofon, który słyszy tylko to, na co pozwoli użytkownik.
- **Dwa języki** - polski i angielski, do wyboru przy pierwszym starcie oraz w Ustawieniach, wraz z jasnym i ciemnym motywem.
- **Aktualizacje bez ryzyka** - nowa wersja instaluje się obok starej i startuje na próbę; jeśli coś pójdzie nie tak, wraca poprzednia. Na najgorszy wypadek jest też tryb ratunkowy.

## Jak zacząć

1. Pobierz obraz USB z zakładki [Releases](https://github.com/Conrad3k/Kons-K1-Sovereign/releases) i nagraj go na pendrive (np. programem Rufus).
2. Uruchom komputer z pendrive'a. Ekran powitalny zapyta o język i motyw, a jeszcze przed decyzją o instalacji pokaże kartę „Twój komputer” - co widzi K1 i czy dostępna będzie szybka grafika.
3. Używaj K1 z pendrive'a albo zainstaluj go na dysku - na całym lub obok Windowsa.

Szczegóły krok po kroku znajdziesz w [instrukcji](docs/INSTRUKCJA.md).

## Wymagania Sprzętowe
By odpalić K1, komputer musi:

- Posiadać 64-bitowy procesor w architekturze X86.
- Mieć uruchomioną funkcję wirtualizacji w BIOSie (bez tego nie odpali aplikacji trzecich, takich jak przeglądarki).
- Posiadać minimum 2GB pamięci RAM.
- Mieć przynajmniej 20GB miejsca na dysku.
- Zalecane jest wsparcie funkcji Secure Boot.

## Wsparcie Akceleracji GPU

System obecnie obsługuje zintegrowane oraz dedykowane karty AMD, jak i zintegrowane karty Intela z serii Intel HD/UHD Graphics (od szóstej generacji procesorów Core) oraz nowsze, do układów Meteor Lake i Arrow Lake. Na starszych kartach K1 działa normalnie, a strony i aplikacje trzecie rysuje procesor. Planowana jest rozbudowa kompatybilności o najnowsze układy Intela i karty Arc.

ISTOTNE: Akceleracja GPU, zwłaszcza AMD, może zawierać błędy i powodować powstawanie artefaktów obrazu. Jeśli jesteś osobą z epilepsją, przed wydaniem 1.0.0 zalecamy nie używać akceleracji.

## Secure Boot

Secure Boot może pozostać włączony. Podpis kryptograficzny K1 nie jest znany płytom głównym, gdyż nie pochodzi od dużej korporacji, dlatego przy pierwszym uruchomieniu trzeba raz dopisać klucz K1 do listy zaufanych. System sam przez to przeprowadza: najpierw wyświetla ekran z informacją, co się za chwilę pokaże i co wybrać, a następnie otwiera MokManagera, w którym dopisuje się klucz. Przy kolejnych uruchomieniach i aktualizacjach nic już nie trzeba robić.

Na części nowszych laptopów należy wcześniej włączyć w BIOSie opcję "Allow Microsoft 3rd Party UEFI CA".

## Kod i Sztuczna Inteligencja
Kod własny systemu został napisany przez następujące modele LLM: 

- Claude Opus 5.5, 5.6 - Odpowiada za cały fundament systemu - Nadzorcę, grafikę i jego wbudowane aplikacje.
- Gemini 4 Neon - Od wersji 0.21.5 pracuje jako drugi główny inżynier systemowy.

Każda sesja wykorzystuje autorski skill "Kons-Dev", dzięki któremu rozwój opiera się o sztywne zasady dokumentacji. Od wersji 0.21.5 staramy się również stosować niezależność względem dostawców modeli LLM i wzajemną weryfikację kodu przez obu głównych inżynierów; Claude i Gemini.
  
Projekt jest nadzorowany przez Konrada Wieczorka, legitymizującego się pseudonimem "Conrad3k", który również jest właścicielem i opiekunem systemu Kons.

Znalazłeś Błąd? Koniecznie przeczytaj "SECURITY"

## Wspierane Wersje 

| Wersja Systemu  | Status Wsparcia         | Aktualizacje Bezpieczeństwa   |
| ------          | ----------------------- | ----------------------------- |
| K1              | Aktywny rozwój (<1.0.0) | Do 31 Stycznia 2028 (minimum) |
| Phoenix         | Nierozpoczęty           | Nieokreślone                  |

## Aktualizacje to Fundament Bezpieczeństwa

Przeprowadzamy je automatycznie, gdy tylko pojawi się nowe stabilne wydanie zarówno Jądra Linuxa, jak i wbudowanej przeglądarki Firefox - za pomocą robota. Równolegle, K1 jest testowany pod kątem luk w kodzie własnym jak i kolejnych sposobów izolacji wrażliwych danych użytkownika. 

Zakończenie wsparcia dla systemu planowane jest na datę nie wcześniejszą niż 31 stycznia 2028. Deklarujemy, że wypełnimy te zobowiązanie, jednakże jeśli wystąpią nieoczekiwane okoliczności, poinformujemy użytkowników zarówno w repozytorium, jak i komunikatem w samym K1. 

## Wizja i Rozwój

W ostatnich latach i miesiącach, agenci LLM wykazali ogromny wzrost swych możliwości. Widzimy wszyscy, gdzie może to prowadzić i jak wielkie zagrożenia w przestrzeni cyfrowej mogą pojawić się na horyzoncie. Dlatego też, K1 jest zaprojektowany tak, jak jest; chcemy zbudować system, który w niepewnych czasach zakłada z góry, że gdzieś może dojść do wyłomu, i nie dopuszcza do tego, by przekształcił się on w efekt domina. Decyzja o upublicznieniu całego kodu źródłowego ma podobne pobudki; system rozwijany przez pojedynczą osobę może zdobyć zaufanie jedynie poprzez fizyczne umożliwienie każdemu zlecenie agentowi LLM analizy kodu, linijka po linijce. 

K1 znajduje się obecnie w fazie weryfikacji, poprawiania kompatybilności oraz audytów przed wydaniem wersji 1.0.0. Dodawane są też nowe funkcje. Projekt stoi na solidnych fundamentach i jest już po kilku niezależnych audytach, jednakże wciąż nie została jeszcze wdrożona pełna funkcjonalność i kompatybilność, której użytkownik oczekuje od nowoczesnego systemu operacyjnego. 

## Bezpieczeństwo, Dług Techniczny i Vibe-Coding

Projekt o takiej skali, pisany przez modele językowe rośnie w wielkości astronomicznie szybko, a co za tym idzie, rośnie też ilość potencjalnych luk w zabezpieczeniach. By temu zaradzić, wypracowaliśmy żelazną zasadę testów oraz audytów, które - w połączeniu z dedykowanymi skillami - mają na celu gruntowną weryfikację każdej nowo dodanej funkcji i funkcjonalności. 

Każda funkcja w kodzie posiada dokumentację. To umożliwia szybkie zrozumienie, co odpowiada za co, minimalizując jednocześnie przyrost technicznego długu. Osobno przeprowadzane są też sesje, w których minimalizowana jest ilość zbędnych współzależności funkcji.
