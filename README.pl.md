<div align="center">

<img src="docs/obrazy/logo.svg" width="88" alt="Znak Kons K1: trzy warstwy papieru w odcieniach terakoty">

# Kons K1 "Sovereign"

**System operacyjny, który z góry zakłada wyłom i nie dopuszcza do efektu domina.**

[English](README.md) &nbsp;|&nbsp; **Polski**

[![Wydanie](https://img.shields.io/github/v/release/Conrad3k/Kons-K1-Sovereign?style=flat-square&label=wydanie&labelColor=262624&color=B55C3E)](https://github.com/Conrad3k/Kons-K1-Sovereign/releases/latest)
[![Budowa](https://img.shields.io/github/actions/workflow/status/Conrad3k/Kons-K1-Sovereign/k1.yml?branch=main&style=flat-square&label=budowa&labelColor=262624)](https://github.com/Conrad3k/Kons-K1-Sovereign/actions/workflows/k1.yml)
[![Licencja Apache 2.0](https://img.shields.io/badge/licencja-Apache_2.0-B55C3E?style=flat-square&labelColor=262624)](LICENSE)
[![Procesor x86-64](https://img.shields.io/badge/procesor-x86--64-B55C3E?style=flat-square&labelColor=262624)](#wymagania-sprzętowe)

[Pobierz](https://github.com/Conrad3k/Kons-K1-Sovereign/releases/latest) &nbsp;·&nbsp;
[Strona projektu](https://konsos.brndd.net) &nbsp;·&nbsp;
[Instrukcja](docs/INSTRUKCJA.md) &nbsp;·&nbsp;
[Architektura](docs/ARCHITEKTURA.md) &nbsp;·&nbsp;
[Historia zmian](CHANGELOG.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/obrazy/pulpit-ciemny.webp">
  <img src="docs/obrazy/pulpit-jasny.webp" alt="Pulpit Kons K1 z otwartymi oknami Pliki i Notatki">
</picture>

</div>

<br>

Stworzony na Jądrze Linuxa System Operacyjny typu "Open-Source", na licencji Apache 2.0. Spośród innych systemów bazujących na jądrze Linuxa wyróżnia się własną [architekturą](docs/ARCHITEKTURA.md), uruchamiając aplikacje trzecie w izolowanych środowiskach, nie rezygnując przy tym z akceleracji GPU.

K1 to pierwsze wydanie systemu Kons, objęte pełnym wsparciem aktualizacyjnym i będące obecnie w fazie aktywnego rozwoju ([więcej niżej](#wizja-i-rozwój)).

## Co potrafi K1

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/obrazy/przegladarka-sesje.webp" alt="Okienko „Którą sesję otworzyć?” z sesjami Ogólna, Bank i Prywatna">
      <h3>Przeglądarka Firefox w izolacji</h3>
      Działa we własnej mikro-maszynie wirtualnej, z osobnymi sesjami: Ogólną, Bankową i Prywatną. Strona, która przejmie przeglądarkę, nie widzi plików ani reszty systemu.
    </td>
    <td width="50%" valign="top">
      <img src="docs/obrazy/ekran-zabezpieczen.webp" alt="Ekran zabezpieczeń K1 z przyciskami Hasło, Uśpij, Uruchom ponownie i Wyłącz">
      <h3>Szyfrowanie danych</h3>
      Pliki, notatki i ustawienia są zaszyfrowane od pierwszego uruchomienia. Hasło ustawia się wyłącznie na ekranie zabezpieczeń (Ctrl+Alt+Del), którego żadna strona nie podrobi.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/obrazy/dzwiek-przestrzenny.webp" alt="Ustawienia dźwięku ze sceną Kons Spatial Audio">
      <h3>Dźwięk</h3>
      Osobna głośność każdej sesji, korektor, dźwięk przestrzenny Kons Spatial Audio oraz mikrofon, który słyszy tylko to, na co pozwoli użytkownik.
    </td>
    <td width="50%" valign="top">
      <img src="docs/obrazy/wyglad.webp" alt="Ustawienia wyglądu: motyw, tapety i język">
      <h3>Dwa języki</h3>
      Polski i angielski, do wyboru przy pierwszym starcie oraz w Ustawieniach, wraz z jasnym i ciemnym motywem.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>Sklep z aplikacjami</h3>
      LibreOffice, Discord oraz Spotify, każda w swojej mikro-maszynie i tylko z dostępem, który Sklep pokazuje przed instalacją.
    </td>
    <td width="50%" valign="top">
      <h3>Wbudowane aplikacje</h3>
      Pliki, Notatki, Podgląd zdjęć, Muzyka (także Hi-Res Lossless), Zegar, Kalkulator, Zasoby i Ustawienia.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>Usypianie</h3>
      Z menu Start, zamknięciem pokrywy albo przyciskiem zasilania. K1 nic nie robi w tle podczas snu, pilnuje baterii i wyłącza komputer, zanim ta się rozładuje.
    </td>
    <td width="50%" valign="top">
      <h3>Aktualizacje bez ryzyka</h3>
      Nowa wersja instaluje się obok starej i startuje na próbę; jeśli coś pójdzie nie tak, wraca poprzednia. Na najgorszy wypadek jest też tryb ratunkowy.
    </td>
  </tr>
</table>

## Jak zacząć

1. **Pobierz** obraz USB z zakładki [Releases](https://github.com/Conrad3k/Kons-K1-Sovereign/releases) i nagraj go na pendrive (np. programem Rufus). Do maszyny wirtualnej albo na płytę wybierz plik ISO - z niego też można zainstalować K1.
2. **Uruchom komputer z pendrive'a.** Ekran powitalny zapyta o język i motyw, a jeszcze przed decyzją o instalacji pokaże kartę „Twój komputer” - co widzi K1 i czy dostępna będzie szybka grafika.
3. **Używaj K1 z pendrive'a albo zainstaluj go na dysku** - na całym lub obok Windowsa.

Szczegóły krok po kroku znajdziesz w [instrukcji](docs/INSTRUKCJA.md).

## Wymagania Sprzętowe

| Część | Wymaganie |
| --- | --- |
| **Procesor** | 64-bitowy, w architekturze X86 |
| **Wirtualizacja** | Uruchomiona w BIOSie (bez tego nie odpali aplikacji trzecich, takich jak przeglądarki) |
| **Pamięć RAM** | Minimum 2 GB |
| **Dysk** | Przynajmniej 20 GB miejsca |
| **Secure Boot** | Zalecane jest wsparcie tej funkcji |

## Wsparcie Akceleracji GPU

| Karta graficzna | Szybka grafika |
| --- | --- |
| **AMD**, zintegrowane oraz dedykowane | Obsługiwana |
| **Intel**, zintegrowane z serii Intel HD/UHD Graphics (od szóstej generacji procesorów Core) oraz nowsze, do układów Meteor Lake i Arrow Lake | Obsługiwana |
| **Starsze karty** | K1 działa normalnie, a strony i aplikacje trzecie rysuje procesor |
| **Najnowsze układy Intela i karty Arc** | Planowana; obraz na ekranie już działa |
| **NVIDIA** | Sam obraz na ekranie, bez akceleracji |

> [!WARNING]
> **ISTOTNE:** Akceleracja GPU, zwłaszcza AMD, może zawierać błędy i powodować powstawanie artefaktów obrazu. Jeśli jesteś osobą z epilepsją, przed wydaniem 1.0.0 zalecamy nie używać akceleracji.

## Secure Boot

Secure Boot może pozostać włączony. Podpis kryptograficzny K1 nie jest znany płytom głównym, gdyż nie pochodzi od dużej korporacji, dlatego przy pierwszym uruchomieniu trzeba raz dopisać klucz K1 do listy zaufanych. System sam przez to przeprowadza: najpierw wyświetla ekran z informacją, co się za chwilę pokaże i co wybrać, a następnie otwiera MokManagera, w którym dopisuje się klucz. Przy kolejnych uruchomieniach i aktualizacjach nic już nie trzeba robić.

> [!TIP]
> Na części nowszych laptopów należy wcześniej włączyć w BIOSie opcję "Allow Microsoft 3rd Party UEFI CA".

## Kod i Sztuczna Inteligencja

Kod własny systemu został napisany przez następujące modele LLM:

| Model | Rola |
| --- | --- |
| **Claude Opus 5.5, 5.6** | Odpowiada za cały fundament systemu - Nadzorcę, grafikę i jego wbudowane aplikacje |
| **Gemini 4 Neon** | Od wersji 0.21.5 pracuje jako drugi główny inżynier systemowy |

Każda sesja wykorzystuje autorski skill "Kons-Dev", dzięki któremu rozwój opiera się o sztywne zasady dokumentacji. Od wersji 0.21.5 staramy się również stosować niezależność względem dostawców modeli LLM i wzajemną weryfikację kodu przez obu głównych inżynierów; Claude i Gemini.

Projekt jest nadzorowany przez Konrada Wieczorka, legitymizującego się pseudonimem "[Conrad3k](https://github.com/Conrad3k)", który również jest właścicielem i opiekunem systemu Kons.

> [!NOTE]
> Znalazłeś Błąd? Koniecznie przeczytaj "[SECURITY](SECURITY)".

## Wspierane Wersje

| Wersja Systemu | Status Wsparcia         | Aktualizacje Bezpieczeństwa   |
| -------------- | ----------------------- | ----------------------------- |
| **K1**         | Aktywny rozwój (<1.0.0) | Do 31 Stycznia 2028 (minimum) |
| **Phoenix**    | Nierozpoczęty           | Nieokreślone                  |

## Aktualizacje to Fundament Bezpieczeństwa

Przeprowadzamy je automatycznie, gdy tylko pojawi się nowe stabilne wydanie zarówno Jądra Linuxa, jak i wbudowanej przeglądarki Firefox - za pomocą robota. Równolegle, K1 jest testowany pod kątem luk w kodzie własnym jak i kolejnych sposobów izolacji wrażliwych danych użytkownika.

Zakończenie wsparcia dla systemu planowane jest na datę nie wcześniejszą niż 31 stycznia 2028. Deklarujemy, że wypełnimy to zobowiązanie, jednakże jeśli wystąpią nieoczekiwane okoliczności, poinformujemy użytkowników zarówno w repozytorium, jak i komunikatem w samym K1.

## Wizja i Rozwój

W ostatnich latach i miesiącach, agenci LLM wykazali ogromny wzrost swych możliwości. Widzimy wszyscy, gdzie może to prowadzić i jak wielkie zagrożenia w przestrzeni cyfrowej mogą pojawić się na horyzoncie. Dlatego też, K1 jest zaprojektowany tak, jak jest; chcemy zbudować system, który w niepewnych czasach zakłada z góry, że gdzieś może dojść do wyłomu, i nie dopuszcza do tego, by przekształcił się on w efekt domina. Decyzja o upublicznieniu całego kodu źródłowego ma podobne pobudki; system rozwijany przez pojedynczą osobę może zdobyć zaufanie jedynie poprzez fizyczne umożliwienie każdemu zlecenie agentowi LLM analizy kodu, linijka po linijce.

K1 znajduje się obecnie w fazie weryfikacji, poprawiania kompatybilności oraz audytów przed wydaniem wersji 1.0.0. Dodawane są też nowe funkcje. Projekt stoi na solidnych fundamentach i jest już po kilku niezależnych audytach, jednakże wciąż nie została jeszcze wdrożona pełna funkcjonalność i kompatybilność, której użytkownik oczekuje od nowoczesnego systemu operacyjnego.

## Bezpieczeństwo, Dług Techniczny i Vibe-Coding

Projekt o takiej skali, pisany przez modele językowe rośnie w wielkości astronomicznie szybko, a co za tym idzie, rośnie też ilość potencjalnych luk w zabezpieczeniach. By temu zaradzić, wypracowaliśmy żelazną zasadę testów oraz audytów, które - w połączeniu z dedykowanymi skillami - mają na celu gruntowną weryfikację każdej nowo dodanej funkcji i funkcjonalności.

Każda funkcja w kodzie posiada dokumentację. To umożliwia szybkie zrozumienie, co odpowiada za co, minimalizując jednocześnie przyrost technicznego długu. Osobno przeprowadzane są też sesje, w których minimalizowana jest ilość zbędnych współzależności funkcji.

## Dokumentacja

| Dokument | Co w nim jest |
| --- | --- |
| [Instrukcja](docs/INSTRUKCJA.md) | Uruchomienie K1 w maszynie wirtualnej i na laptopie, instalacja, aktualizacje, Secure Boot, budowa i testy |
| [Architektura](docs/ARCHITEKTURA.md) | Mapa repozytorium, budowa i przebieg startu, konwencje i najważniejsze mechanizmy |
| [Znane braki i ryzyka](docs/RYZYKA.md) | Przed czym system jeszcze nie chroni albo chronić nie może, obecne zabezpieczenia i plany |

Pozostała dokumentacja techniczna (specyfikacja, ADR-y, opisy komponentów i słownik) znajduje się w katalogu [`docs/`](docs/).
