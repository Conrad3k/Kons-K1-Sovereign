# Kons K1 "Sovereign"
Stworzony na Jądrze Linuxa System Operacyjny typu "Open-Source", na licencji Apache V2.0. Spośród innych systemów bazujących na jądrze Linuxa wyróżnia się własną architekturą, uruchamiając aplikacje trzecie w izolowanych środowiskach, nie rezygnując przy tym z akceleracji GPU. 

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

W obecnej wersji, należy pierwotnie wyłączyć w BIOSie Secure Boot, i następnie aktywować go w instalatorze już po instalacji systemu. Wynika to z faktu, że podpis kryptograficzny K1 nie jest znany płytom głównym, gdyż nie pochodzi od dużej korporacji. Do wydania 1.0.0, planowane jest usunięcie tej przeszkody.

## Kod i Sztuczna Inteligencja
Kod własny systemu został napisany przez następujące modele LLM: 

- Claude Opus 5.5, na poziomie wysiłku "High" - Odpowiada za cały fundament systemu - Nadzorcę, grafikę i jego wbudowane aplikacje.
- Gemini 4 Neon, na poziomie wysiłku "High" - Audyty, testy i poprawki drobnych błędów. Odpowiada za wydawanie jedynie drobnych poprawek; Jego zdolności oceniono na zbyt małe na nadanie kompetencji Opusa. 

Dodatkowe modele używane wcześniej, z niewielkim wkładem: Fable 5.2 High, GPT-6 Astra High.
  
Projekt jest nadzorowany przez Konrada Wieczorka, legitymizującego się pseudonimem "Conrad3k", który również jest właścicielem i opiekunem systemu Kons.

Znalazłeś Błąd? Koniecznie przeczytaj "SECURITY"

## Wspierane Wersje 

| Wersja Systemu  | Status Wsparcia     |
| ------          | ---------------     |
| K1              | Aktywny rozwój      |


## Aktualizacje to Fundament Bezpieczeństwa

Przeprowadzamy je automatycznie, gdy tylko pojawi się nowe stabilne wydanie zarówno Jądra Linuxa, jak i wbudowanej przeglądarki Firefox - za pomocą robota. Równolegle, K1 jest testowany pod kątem luk w kodzie własnym jak i kolejnych sposobów izolacji wrażliwych danych użytkownika. 

## Etap Rozwoju i Dalsza Wizja

K1 znajduje się obecnie w finalnej fazie weryfikacji, poprawiania kompatybilności oraz audytów przed wydaniem wersji 1.0.0. Dodawane są też ostatnie funkcje. Po wydaniu, aktualizacje zabezpieczeń będą dostarczane zarówno w sposób automatyczny przez wbudowanego Robota (Jądro, Przeglądarka), jak i przez twórców projektu. 

Zakończenie wsparcia dla systemu nie ma obecnie planowanej daty. Chcemy wspierać i rozwijać go w jak najdłuższym horyzoncie czasowym, a jeśli się to zmieni, poinformujemy użytowników zarówno w repozytorium, jak i komunikatem w samym K1. 

## Bezpieczeństwo, Dług Techniczny i Vibe-Coding

Projekt o takiej skali, pisany przez modele językowe rośnie w wielkości astronomicznie szybko, a co za tym idzie, rośnie też ilość potencjalnych luk w zabezpieczeniach. By temu zaradzić, wypracowaliśmy żelazną zasadę testów oraz audytów, które - w połączeniu z dedykowanymi skillami - mają na celu gruntowną weryfikację każdej nowo dodanej funkcji i funkcjonalności. 

Każda funkcja w kodzie posiada dokumentację. To umożliwia szybkie zrozumienie, co odpowiada za co, minimalizując jednocześnie przyrost technicznego długu. Osobno przeprowadzane są też sesje, w których minimalizowana jest ilość zbędnych współzależności funkcji.
