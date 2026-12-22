**Polski** | [English](README.en.md)

# Kons K1 "Sovereign"
Stworzony na Jądrze Linuxa System Operacyjny typu "Open-Source", na licencji Apache 2.0. Spośród innych systemów bazujących na jądrze Linuxa wyróżnia się własną architekturą, uruchamiając aplikacje trzecie w izolowanych środowiskach, nie rezygnując przy tym z akceleracji GPU. 

K1 to pierwsze wydanie systemu Kons, objęte pełnym wsparciem aktualizacyjnym i będące obecnie w fazie aktywnego rozwoju (więcej niżej). 

## Wymagania Sprzętowe
By odpalić K1, komputer musi:

- Posiadać 64-bitowy procesor w architekturze X86.
- Mieć uruchomioną funkcję wirtualizacji w BIOSie (bez tego nie odpali aplikacji trzecich, takich jak przeglądarki).
- Posiadać minimum 2GB pamięci RAM.
- Mieć przynajmniej 20GB miejsca na dysku.
- Zalecane jest wsparcie funkcji Secure Boot.

## Wsparcie Akceleracji GPU

System obecne obsługuje zintegrowane oraz dedykowane karty AMD, jak i karty Intela z serii Intel HD/UHD Graphics. Planowana jest rozbudowa kompatybilności o nowsze układy Intela.

ISTOTNE: Akceleracja GPU, zwłaszcza AMD, może zawierać błędy i powodować powstawanie artefaktów obrazu. Jeśli jesteś osobą z epilepsją, przed wydaniem 1.0.0 zalecamy nie używać akceleracji.

## Secure Boot

Przy pierwszym uruchomieniu, należy wyłączyć w BIOSie Secure Boot, i następnie aktywować go w instalatorze już po instalacji systemu. Wynika to z faktu, że podpis kryptograficzny K1 nie jest znany płytom głównym, gdyż nie pochodzi od dużej korporacji. 

## Kod i Sztuczna Inteligencja
Kod własny systemu został napisany przez następujące modele LLM: 

- Claude Opus 5.5, na poziomie wysiłku "High" - Odpowiada za cały fundament systemu - Nadzorcę, grafikę i jego wbudowane aplikacje.
- Gemini 4 Neon, na poziomie wysiłku "xHigh" - Od wersji 0.21.5 pracuje jako drugi główny inżynier systemowy.

Każda sesja wykorzystuje autorski skill "Kons-Dev", dzięki któremu rozwój opiera się o sztywne zasady dokumentacji. Od wersji 0.21.5 staramy się również stosować niezależność względem dostawców modeli LLM i wzajemną weryfikację kodu przez obu głównych inżynierów; Claude i Gemini.
  
Projekt jest nadzorowany przez Konrada Wieczorka, legitymizującego się pseudonimem "Conrad3k", który również jest właścicielem i opiekunem systemu Kons.

Znalazłeś Błąd? Koniecznie przeczytaj "SECURITY"

## Wspierane Wersje 

| Wersja Systemu  | Status Wsparcia         | Aktualizacje Bezpieczeństwa   |
| ------          | ----------------------- | ----------------------------- |
| K1              | Aktywny rozwój (<1.0.0) | Do 31 Stycznia 2028 (minimum) |

## Aktualizacje to Fundament Bezpieczeństwa

Przeprowadzamy je automatycznie, gdy tylko pojawi się nowe stabilne wydanie zarówno Jądra Linuxa, jak i wbudowanej przeglądarki Firefox - za pomocą robota. Równolegle, K1 jest testowany pod kątem luk w kodzie własnym jak i kolejnych sposobów izolacji wrażliwych danych użytkownika. 

Zakończenie wsparcia dla systemu planowane jest na datę nie wcześniejszą niż 31 stycznia 2028. Deklarujemy, że wypełnimy te zobowiązanie, jednakże jeśli wystąpią nieoczekiwane okoliczności, poinformujemy użytkowników zarówno w repozytorium, jak i komunikatem w samym K1. 

## Wizja i Rozwój

W ostatnich latach i miesiącach, agenci LLM wykazali ogromny wzrost swych możliwości. Widzimy wszyscy, gdzie może to prowadzić i jak wielkie zagrożenia w przestrzeni cyfrowej mogą pojawić się na horyzoncie. Dlatego też, K1 jest zaprojektowany tak, jak jest; chcemy zbudować system, który w niepewnych czasach zakłada z góry, że gdzieś może dojść do wyłomu, i nie dopuszcza do tego, by przekształcił się on w efekt domina. Decyzja o upublicznieniu całego kodu źródłowego ma podobne pobudki; system rozwijany przez pojedynczą osobę może zdobyć zaufanie jedynie poprzez fizyczne umożliwienie każdemu zlecenie agentowi LLM analizy kodu, linijka po linijce. 

K1 znajduje się obecnie w fazie weryfikacji, poprawiania kompatybilności oraz audytów przed wydaniem wersji 1.0.0. Dodawane są też nowe funkcje. Projekt stoi na solidnych fundamentach i jest już po kilku niezależnych audytach, jednakże wciąż nie została jeszcze wdrożona pełna funkcjonalność i kompatybilność, której użytkownik oczekuje od nowoczesnego systemu operacyjnego. 

## Bezpieczeństwo, Dług Techniczny i Vibe-Coding

Projekt o takiej skali, pisany przez modele językowe rośnie w wielkości astronomicznie szybko, a co za tym idzie, rośnie też ilość potencjalnych luk w zabezpieczeniach. By temu zaradzić, wypracowaliśmy żelazną zasadę testów oraz audytów, które - w połączeniu z dedykowanymi skillami - mają na celu gruntowną weryfikację każdej nowo dodanej funkcji i funkcjonalności. 

Każda funkcja w kodzie posiada dokumentację. To umożliwia szybkie zrozumienie, co odpowiada za co, minimalizując jednocześnie przyrost technicznego długu. Osobno przeprowadzane są też sesje, w których minimalizowana jest ilość zbędnych współzależności funkcji.
