# Kons K1 Sovereign — zasady i przewodnik dla asystentów

Jedno źródło zasad i przewodnik dla każdego asystenta pracującego w tym repo (Claude, Codex i inni). `CLAUDE.md` dołącza
ten plik, inni asystenci czytają go bezpośrednio; skill `kons-dev` tylko na niego wskazuje (ADR 0095). Zmieniasz zasadę
albo przewodnik — zmieniaj ten plik. Ten plik to zasady i nawigacja: szczegóły są w `docs/` (tabela „Gdzie czego szukać”
niżej) — czytaj je, gdy praca dotyczy danej części.

## Projekt
Własny system operacyjny na jądrze Linux: nasz initramfs, init, nadzorca usług i grafika w C,
statycznie z musl. Budowany skryptami w `scripts/`, testowany w QEMU, CI w GitHub Actions (`main` i `beta`).

- Architektura w skrócie, niezmienniki bezpieczeństwa, mapa kodu, przepisy (nowa usługa, aplikacja, aplikacja ze
  Sklepu, komunikat, opcja jądra, wygląd), testy, proces, scalanie i raport: **niżej w tym pliku (rozdziały 1–10)**.
- Specyfikacja nadrzędna: `docs/SPEC.md` (zmiany tylko przez ADR w `docs/adr/`).
- Mapa repo, konwencje, wersje: `docs/ARCHITEKTURA.md`. Testy: `docs/TESTY.md`. Wygląd: `docs/WYGLAD.md`.
  Pojęcia (jedno słowo = jedno znaczenie): `docs/SLOWNIK.md`.
- Historia zmian: `CHANGELOG.md`; wersja: `VERSION` (SemVer, tagi `k1-vX.Y.Z`).
- **Plan — jedno miejsce (ADR 0035):** co teraz, mapa drogi (wersje MINOR z tematami: 0.14 Aplikacje, 0.15–0.18 porządki, 0.19 Przeprowadzka, 0.21 Skalowanie, 0.22 Gałąź Beta, 0.25 Wersje aplikacji, 0.29 Spokojny start i sen, 0.33 Modularność jądra, 0.34 Pewna instalacja, pamięć i sprzęt…),
  otwarte decyzje: `docs/DO_ZROBIENIA.txt`; kroki bieżącej wersji: jej plan `docs/PLAN-<wersja>.txt` (jeden krok =
  jeden czat = jeden PR, zakres zamrożony). Tu stanu nie powtarzamy.

## Właściciel
- Pisze po polsku; kod piszą dla niego asystenci. Dokumentacja, treść PR-ów i raporty — po polsku; commity,
  tytuły PR-ów, opisy w Actions i komentarze w kodzie — po angielsku. To, co widzi użytkownik w systemie, jest **w dwóch językach** — niżej „Dwa języki”.
  Autorem głównym każdego PR jest Conrad3k, znany jako Konrad Wieczorek. Asystent, jako agent LLM, jest współautorem, gdyż to człowiek musi
  ponosić odpowiedzialność.
- **README:** domyślne `README.md` jest po angielsku, polskie to `README.pl.md`. Właściciel zmienia tylko polski
  `README.pl.md`; asystent od razu przenosi zmianę do `README.md` (ta sama treść i kolejność). Gdy się różnią, liczy się
  polski. Krótka angielska część jest też na końcu `SECURITY`.
- **Opis każdego wydania zaczyna się po angielsku** (decyzja właściciela 2026-12-25, od 0.30.0; K1 będzie widoczny dla dużo
  szerszej publiczności): na samej górze angielski opis zmian, niżej ten sam opis po polsku. Tak samo wpis wersji w
  `CHANGELOG.md` — układ w §9; pilnuje tego `sprawdz-czytelnosc`.
- Po każdej nowej wersji podaj bezpośredni link do ISO i obrazu USB z wydania:
  `https://github.com/Conrad3k/Kons-K1-Sovereign/releases/download/k1-v<wersja>/k1-<wersja>.iso` oraz
  `…/k1-<wersja>-usb.img.xz` — dopiero gdy wydanie naprawdę istnieje.
- Testy przeprowadzane są na ThinkPadzie X230 (UEFI, Secure Boot), Lenovo IdeaPad 110-15ISK, a od 0.14.8
  na ASUS ROG Zephyrus G14 2022 (AMD, Radeon; obok Windowsa).

## Czytelność (decyzja właściciela, 2026-11-09)
System ma być czytelny i intuicyjny od środka, także gdy rośnie. Części może być dużo (izolacja tego
wymaga), ale każda jest mała, robi jedną rzecz i wygląda jak pozostałe.
1. **Limity wielkości:** plik `.c` ≤ 600 wierszy, funkcja ≤ 80 wierszy (bez `src/zewnetrzne/`); pliki testów
   (`testy/**/*.c`) też ≤ 600 wierszy (bez limitu funkcji — długa lista sprawdzeń czyta się dobrze). Większe —
   podziel; wyjątek tylko z komentarzem `/* k1: limit — <powód> */` i wpisem w opisie PR-a. Sprawdza to
   skrypt w testach.
2. **Każda wersja MINOR kończy się porządkami:** co usunąć, scalić, uprościć — wynik w CHANGELOG
   („Porządki”). Małe dawki zamiast dużej akcji raz na kilka miesięcy.
3. **Rozwiązania tymczasowe mają termin:** komentarz `/* k1: tymczasowe — usunąć w <wersja/etap> */`
   i wpis w `docs/DO_ZROBIENIA.txt` (sekcja „Tymczasowe”); przy porządkach sprawdzamy terminy.
4. **Słownik:** nowe pojęcie = wiersz w `docs/SLOWNIK.md`; kod, dokumenty i komunikaty w systemie używają
   tych samych słów. Nie wprowadzaj synonimów.
5. **Nowe rzeczy jako wiersz w tabeli:** jak aplikacje (`K1_APLIKACJE`) — typy plików, strefy, kanały.
   Jeśli dodanie czegoś wymaga zmian w wielu miejscach, najpierw zrób z tego jedną tabelę.
6. **Dokumenty nie mogą zostać w tyle:** każda usługa i aplikacja ma opis (`docs/komponenty/`), każdy
   komunikat — wpis w dokumencie swojego kanału; sprawdza to test.
7. **Dziel przed rozbudową:** zanim dodasz dużą funkcję do pliku blisko limitu, najpierw podziel go
   (osobny commit), potem dodawaj.
8. **Dokumenty opisują stan, nie historię** (ADR 0095): przy zmianie przepisz zdanie tak, by mówiło, jak jest teraz —
   nie dopisuj „od 0.x.y …” na końcu akapitu. Historia jest w `CHANGELOG.md`, decyzje i ich powody — w ADR. Szczegóły
   jednej części idą do jej dokumentu (`docs/komponenty/`), nie do `AGENTS.md`; tu — zasada i odnośnik.

Wszystko, co da się sprawdzić (limity, opisy usług, aplikacji i komunikatów, wpisy „Tymczasowe”, spis ADR, ścieżki
`docs/…`), sprawdza `scripts/sprawdz-czytelnosc.py` (pierwszy krok `test-m1`) — przed commitem:
`python3 -I scripts/sprawdz-czytelnosc.py`. Komentarze i commity po angielsku; nazwy w kodzie po polsku, zgodnie ze
słownikiem.

## Dwa języki (decyzja właściciela, 2026-12-22; ADR 0100)
K1 mówi po polsku albo po angielsku. Pod spodem zostaje polski: kod, nazwy części (Nadzorca to zawsze Nadzorca), pliki, dziennik,
raport. Zmienia się tylko to, co widzi użytkownik.
1. **Nowy tekst powstaje od razu w obu językach**, w tym samym commicie: polski w kodzie jako `T("…")`, angielski w `jezyki/angielski/`.
   Dotyczy to wszystkiego: okien, przycisków, okienek, błędów, opisów aplikacji, menu GRUB-a i ekranu awarii (te dwa — oba naraz).
2. **Bez pary nie ma budowy.** `python3 -I scripts/jezyki.py sprawdz` mówi, czego brakuje, `brakuje` — wiersze do wklejenia. Nie omijaj
   sprawdzenia komentarzem „bez tłumaczenia”, gdy użytkownik ten tekst zobaczy.
3. **Nowe okno albo zakładka** trafia do przeglądu w `scripts/test-jezyk.sh`; zrzut po angielsku obejrzyj — angielski bywa dłuższy.
4. **Nowa aplikacja w strefie** dostaje język systemu (przepis w §6); gdy ma osobne wersje językowe — dwie tabele pakietów.
Jak pisać: przepis „Tekst w dwóch językach” (§6) i `docs/komponenty/jezyki.md`; angielskie nazwy — `docs/SLOWNIK.md`.

## Bezpieczeństwo (bez wyjątków)
- Sekretu `K1_KLUCZ_PODPISU` nie wpisuj nigdy do repo ani do rozmowy i nie proś o niego — właściciel
  dodaje go sam w GitHub Actions. Prywatny klucz Secure Boot (`build/gen/sb/k1-sb.key`) jest kasowany po
  podpisaniu i nie trafia nigdzie. Klucza deweloperskiego nie proponujemy do wpisania w MOK.
- Niezmienniki z §4 niżej (klatki usług, kanały, brak ścieżek dla aplikacji, dm-verity, podpisy) zmienia
  się tylko przez ADR.

## Robot aktualizacji (ADR 0047)
Trzeci „asystent”: `.github/workflows/robot.yml` (opis: `docs/komponenty/robot.md`). Raz dziennie wydaje sam wersje PATCH
z poprawionym jądrem Linux, mikrokodem Intela i pakietami przeglądarki — zmienia tylko `jadro/wersja.env`, `strefy/baza.txt`, `strefy/przegladarka.txt`,
tabele aplikacji ze Sklepu (`strefy/<aplikacja>.txt`, od 0.14.0 krok 2b — ADR 0066 pkt 6; błąd przy aplikacji to Issue, nie
czerwone wydanie; od 0.25.0 tylko razem z nowym obrazem bazowym, z nową wersją aplikacji w `strefy/sklep.txt`), `VERSION`,
`CHANGELOG.md`, na gałęziach `robot/…`. Działa w pełnym trybie (scala i wydaje sam). **Robot aplikacji** (ADR 0094,
`.github/workflows/robot-aplikacje.yml`) raz dziennie daje aplikacjom ze Sklepu nowe wersje bez wydania K1 — zmienia tylko
`strefy/<aplikacja>.txt` i `strefy/sklep.txt`, w tej samej kolejce i z tą samą etykietą „robot”; katalog Sklepu i obrazy
robi po scaleniu workflow „Store apps” (`sklep.yml`).
- Na start pracy sprawdź też otwarte PR-y robota (etykieta „robot”), Issue „robot” i ostatnie biegi „Robot K1” i „Robot Store”;
  Issue robota naprawiasz jak czerwone CI.
- Przed scaleniem PR-a, który zmienia `VERSION`: zaktualizuj gałąź z `origin/beta` (dla Bety; `origin/main` dla `main` i robota) tuż przed scaleniem i sprawdź `VERSION` na
  `origin/main` i `origin/beta` — jeśli robot albo Beta zajęły numer, nowa wersja bierze następny wolny, a jej wpis w CHANGELOG idzie nad nowszym wpisem.
  Nie scalaj w trakcie budowy wydania na `main`. Otwarty PR robota, który przeszkadza, możesz zamknąć — robot zrobi nowy
  następnego dnia.
- Robot wydaje z `main` — każdy scalony krok planu trafia do laptopów z najbliższym wydaniem robota, przed wydaniem swojej
  wersji. Krok w `main` musi więc być gotowy dla użytkownika; krok, który zostawia coś w połowie albo zmienia drogę
  aktualizacji, idzie z wyłączonym robotem. Numer wydania z planu może zająć robot — wtedy wydanie bierze następny wolny.
- MINOR (nowy temat) i kroki planów robią ludzie; ręczna zmiana jądra albo pakietów strefy — tylko w kroku planu albo gdy
  robot nie umie (Issue „robot”), nigdy równolegle z otwartym PR-em robota. Na czas dużych prac robota wyłącza się (Actions →
  Disable workflow) z wpisem w `docs/DO_ZROBIENIA.txt` („Tymczasowe”, z terminem).
- Listy odrzuconych opcji jądra (`jadro/k1-odrzucone.txt`, `jadro/strefa-odrzucone.txt`) i łatki jądra (`jadro/latki/`, ADR 0119) zmienia tylko człowiek;
  łatka nigdy nie wstrzymuje robota — niepasującą budowa pomija, a robot zakłada Issue.

## Praca we dwóch i z innymi asystentami 
- **Jedno zadanie — jeden asystent.** Zanim zaczniesz punkt z `docs/DO_ZROBIENIA.txt`, sprawdź otwarte
  PR-y i oznacz punkt `[w toku: <Asystent>, gałąź …]` (np. `Claude`, `Codex`) w tym samym pierwszym commicie; po scaleniu zmień na `[x]`. Nie ruszaj punktu oznaczonego przez innego asystenta.
- Własne gałęzie: Claude `claude/…`, Codex `codex/…`, inni asystenci własny prefiks (np. `agent/…`). Sesja na gałęzi Beta (ADR 0090) zaczyna się od `scripts/synchronizuj-bete.sh <gałąź>` (od świeżego `origin/beta` ze scalonym `origin/main`; bez przepisywania historii cudzych gałęzi).
- Małe PR-y, jeden temat każdy. Pliki, które zmieniają prawie wszyscy (`VERSION`, `CHANGELOG.md`,
  `docs/DO_ZROBIENIA.txt`), zmienia ten, kto robi wydanie — inni dopisują swoje zmiany w opisie PR-a.
- Repozytorium jest publiczne od początku (ADR 0040, 0085 — nigdy żadnych sekretów w repo; commity, PR-y i wydania
  rzeczowo, według konwencji z §9): po zakończeniu pracy i zielonych
  testach scalaj PR do `beta` sam (squash, albo `--merge`, gdy gałąź ma commit scalenia z `origin/main`, z wyraźnym opisem commita; do `main` tylko robot, przeniesienie do Głównej na słowo właściciela albo pilna poprawka na jego wyraźne słowo — ADR 0090). CI na `main` i `beta` tylko buduje i tworzy wydanie, gdy `VERSION` ma nową
  wersję — bez testów (decyzja właściciela 2026-11-17: testy idą na PR-ze, przed scaleniem).
- Główny autor każdego PR to właściciel, tak jak opisane wyżej.

## Środowisko i testy
- Start pracy: `scripts/przygotuj-srodowisko.sh && scripts/zbuduj.sh` (bez KVM ok. 5 min budowy, z jądrem dłużej).
  Szybko: `make && make -j4 -O testy-host` (ok. 1,5 min).
- Przed scaleniem zmian w systemie (kod, skrypty, jądro) — decyzja właściciela 2026-11-14 (repo publiczne, CI bez
  limitu minut): **lokalnie** `scripts/test-m1.sh` (czytelność, testy na hoście, fuzzing, start, testy w systemie)
  i skrypty QEMU zmienianej części (`scripts/test-<część>.sh`, mapa w `docs/TESTY.md`); **pełny komplet** — CI na
  PR-ze (etykieta `testy`, z KVM ok. 40 min testów). Scalasz dopiero, gdy CI na PR-ze jest zielone (wyjątek:
  przeniesienie Bety do Głównej — bez etykiety, decyzja właściciela 2026-12-18; §9). **Przeglądarki
  (Firefox w strefie) nie testuje CI** (decyzja właściciela 2026-11-17): sprawdza ją właściciel na sprzęcie i zgłasza
  błędy, a asystent odtwarza je na stanowisku (`scripts/stanowisko.sh`) i poprawia; testy części K1 pod nią (strefa, łącznik,
  dysk sesji, kompozytor) zostają w CI. Nie dodawaj z powrotem testu QEMU z Firefoksem bez decyzji właściciela. Pełny
  `scripts/testy.sh` w kontenerze (bez KVM ok. 40 min) — tylko gdy CI nie działa. Sama dokumentacja — bez testów.
- **Testy aplikacji ze Sklepu** (pobieranych, nie wbudowanych — np. Discord, `scripts/test-discord.sh`; decyzja właściciela
  2026-12-02): uruchamia je lokalnie czat, który pracuje nad tą aplikacją; **nie wchodzą** do pełnego kompletu
  (`scripts/testy.sh`, CI). Testy części K1, z których aplikacje korzystają (Sklep, obraz bazowy, przekaźnik, czytnik
  paczki producenta — także na hoście), zostają w komplecie.
- **Prawdziwy Discord na stanowisku przed wydaniem** (decyzja właściciela 2026-12-12): wydanie, które zmienia Discorda
  albo strefy (VMM, `gosc`, kompozytor, przekaźnik, obraz bazowy, warstwa aplikacji), czeka na przebieg prawdziwego
  Discorda na stanowisku — z serwerem dźwięku i piaskownicą jak w strefie, do ekranu logowania, bez awarii okna
  (`docs/TESTY.md`, „Prawdziwy Discord na stanowisku”); wynik w opisie PR-a. Wydania robota — bez tego.
- Nie edytuj skryptów ani kodu, gdy budowanie albo testy działają w tle.
- **Zrzuty wzorcowe** (0.10.2, decyzja właściciela D3): wygląd okien K1 pilnuje `scripts/test-wzorce.sh` (`testy/wzorce/`).
  Wzorce zmienia się dopiero po „OK” właściciela na obrazy „przed / po” (`scripts/przyjmij-wzorce.sh`, `docs/TESTY.md`).
- Zrzuty ekranu z testów: `build/testy/m4-*.png` (pulpit i aplikacje) i `build/testy/<część>-*.png`. Obraz do maszyny wirtualnej:
  `build/wynik/k1-<wersja>.iso` (CI: Releases).

---

# Praca nad K1

Przewodnik po pracy w repo. Prawdą są dokumenty — gdy przewodnik i dokument się różnią, wygrywa dokument, a ten plik
poprawia się w tym samym PR-ze.

**Gdzie czego szukać:**

| Dokument | Co w nim jest |
|---|---|
| `AGENTS.md` (wyżej) | wspólne zasady asystentów: właściciel, bezpieczeństwo, robot aktualizacji, praca wielu asystentów, **czytelność** |
| `docs/MAPA-KODU.md` | każdy moduł `.c` w jednym wierszu (skrót — §3 niżej); pilnuje `sprawdz-czytelnosc.py` |
| `docs/PULAPKI.md` | pułapki, które już wystąpiły (jądro, QEMU, strefy, Firefox, GRUB, kanały, CI) — przed szukaniem błędu |
| `docs/SPEC.md` | specyfikacja nadrzędna; zmiany tylko przez ADR (`docs/adr/`, dopisek `[korekta: ADR NNNN]`) |
| `docs/DO_ZROBIENIA.txt` | **co teraz i co dalej**, decyzje właściciela, rzeczy tymczasowe |
| `docs/ARCHITEKTURA.md` | mapa repo, przebieg startu, konwencje, wersjonowanie, najważniejsze mechanizmy (Sklep, aktualizacje, tryb ratunkowy, obraz wydania) |
| `docs/SLOWNIK.md` | pojęcia K1 — jedno słowo, jedno znaczenie |
| `docs/TESTY.md` | warstwy testów, `k1qemu.py`, jak uruchamiać |
| `docs/komponenty/jezyki.md` | **dwa języki**: jak działają, jak napisać tekst, jaki angielski, co pilnuje kompletu |
| `docs/komponenty/*.md` | każda usługa: cel, granica zaufania, uprawnienia, kanały, testy |
| `docs/komponenty/szybka-grafika.md`, `raptor-bridge.md` | przewodniki po dwóch największych drogach strefy: grafika i filmy kartą (Mesa → VMM → pośrednik → karta → warstwa ekranu) i sieć (przekaźnik → vsock → VMM z łącznikiem → nadzorca) |
| `docs/komponenty/pamiec.md` | pamięć komputera (RAM): kto ile dostaje, podział z planem, otwieranie kilku aplikacji, brak pamięci, jak czytać Zasoby |
| `docs/RYZYKA.md`, `docs/ZALEZNOSCI.md`, `docs/WYGLAD.md` | znane braki, obce biblioteki, ustalenia wyglądu |
| `docs/INSTRUKCJA.md` | instrukcja: maszyna wirtualna, pendrive, instalacja, aktualizacje, Secure Boot, budowa i testy (README pisze opiekun projektu) |
| `docs/ENGLISH/` | angielskie wersje `ARCHITEKTURA.md`, `INSTRUKCJA.md` i `RYZYKA.md`; zmiana w polskim idzie od razu też do nich, a gdy się różnią, liczy się polski |

## 1. Na start sesji

1. Gałąź robocza (`claude/…`, `codex/…`, `agent/…`) przez `scripts/synchronizuj-bete.sh <gałąź>` (od `origin/beta`
   + scalenie `origin/main`, konflikty `VERSION` i `CHANGELOG.md` rozstrzyga `scripts/scal-galezie.py`; ADR 0090).
   Od `origin/main` tylko przeniesienie do Głównej albo pilna poprawka na wyraźne słowo właściciela (gdy wypychanie
   z nadpisaniem jest zablokowane → `git merge -s ours origin/<gałąź>` i zwykły push).
2. Otwarte PR-y i zgłoszenia (`gh pr list`, `gh issue list`, gdzie działa tylko REST — `gh api repos/Conrad3k/Kons-K1-Sovereign/pulls`, `…/issues`;
   albo MCP `list_pull_requests`, `list_issues`: etykiety `feedback`, `błąd`, `pomysł`).
   Punkt z `DO_ZROBIENIA.txt` oznacz `[w toku: <Asystent>, gałąź …]` w pierwszym commicie; punktów innych asystentów nie ruszaj.
3. Ostatni run „K1 build and tests” na `main` i `beta` (sama budowa i wydanie) — czerwony naprawiasz najpierw. **Robot**
   (ADR 0047): otwarte PR-y robota (gałęzie `robot/…`, etykieta „robot”), Issue „robot”, ostatni bieg workflow
   „Robot K1: system update” — Issue robota naprawiasz jak czerwone CI.
4. Środowisko: `scripts/przygotuj-srodowisko.sh && scripts/zbuduj.sh` (szybko: `make && make -j4 -O testy-host`).
   Jeśli środowisko nie ma KVM — QEMU działa w emulacji (TCG); pełny komplet testów robi CI na PR-ze (§9).

## 2. Czym jest K1

**Nie dystrybucja.** Z Linuksa bierze tylko jądro (własna, minimalna konfiguracja). Reszta to nasz kod
w C, statycznie z musl: bez powłoki, pakietów, systemd, X11/Wayland, bibliotek współdzielonych i drzewa
FHS (`/usr`, `/etc`, `/bin`…). Docelowo dwa światy (SPEC §4): **natywny** (nasz kod) i **strefy** —
mikro-maszyny wirtualne dla obcych aplikacji (ADR 0020). Pliki między nimi tylko przez Pliki K1
i Gatekeepera (ADR 0027).

**Start (wydania):**
```
firmware UEFI → shim (Microsoft) → GRUB (Canonical) → k1.efi z miejsca A albo B w K1-EFI
  k1.efi = jądro + wbudowana linia poleceń + initramfs z rdzeniem, podpisane kluczem K1 (MOK)
→ /init = k1-initramfs: rdzeń (SquashFS + dm-verity, skrót z linii poleceń) → switch_root
→ /rdzen/init (PID 1): sysctl, montowania, sieroty, sygnały, wyłączanie
→ /rdzen/system/nadzorca (root): usługi i aplikacje w klatkach, kanały, logi, restarty
     ladowacz (116, przed usługami; ADR 0134): startowany przed klatką nadzorcy, montuje sterowniki.img (dm-verity)
       w /rdzen/jadro/sterowniki i ładuje podpisane moduły jądra; w trybie ratunkowym albo bez obrazu blokuje
       kernel.modules_disabled=1 i kończy pracę
     skarbiec (103) → ekran (101) → wejscie (100) → gui (102) albo logowanie (104, gdy jest hasło)
     aplikacje (200+) na prośbę gui; instalator (105) na prośbę okna Instalatora; czytnik (106) na prośbę Plików, pisarz (113) po geście w Plikach (zapis na pendrive, ADR 0116), dekoder (107) na prośbę Plików i Podglądu;
       dekoder_muzyki (112) na prośbę Muzyki (ADR 0084: jeden plik muzyki → opis albo próbki F32 48 kHz)
     zwiadowca (114) na pytanie nadzorcy, jeden proces na pytanie: co jest na partycji K1-EFI, w tablicy partycji i we wpisach UEFI
       (ADR 0122: nadzorca sam nie czyta danych, których K1 nie wytworzył)
     siec (108) przy starcie: adres od routera (DHCP) dla karty z kablem, adres ustawia nadzorca (ADR 0039); potem
       zegar z internetu (kilka serwerów, większość zgodna), zegar ustawia nadzorca; Wi-Fi (ADR 0041): kartę, radio
       (rfkill) i szukanie sieci (nl80211) obsługuje nadzorca, opisy sieci z powietrza czyta siec w klatce
     dzwiek (111, przy starcie; ADR 0054): jedyny proces z kartą dźwiękową (węzły /dev/snd od nadzorcy), miesza
       dźwięk klientów (gui, Ustawienia, VMM stref z oknem) z ich pierścieni, głośność K1 i każdej sesji, słuchawki, mikrofon
     bluetooth (115, przy starcie; ADR 0127): klawiatury, myszy, słuchawki i głośniki bez kabla; gniazda i węzły klawiatur
       otwiera nadzorca, dane z powietrza czyta usługa w klatce, klucze trzyma w skarbcu
     filmy (109: pytanie przy starcie, co karta rozpakowuje → Ustawienia; 400 + nr: dekoder filmów strefy nr — węzeł render
       i915, prośby ze strefy pole po polu, klatki NV12 w oknie; ADR 0049, 0063)
     posrednik (110: pytanie przy starcie, czy karta obsługuje szybką grafikę → Ustawienia; 500 + nr: pośrednik grafiki
       strefy nr — most native context, prośby ze strefy pole po polu, bufory jako dma-buf dla VMM-a; ADR 0049 pkt 7)
     lacznik (600 + nr strefy, na prośbę VMM-a; ADR 0124): czyta prośby stron o połączenie i odpowiedzi DNS, oddaje VMM-owi
       adres i port; bajty stron idą dalej przez VMM
     logowanie (104) także po uśpieniu z hasłem: ekran hasła nad sesją, która czeka pod spodem (ADR 0109, 0110)
     strefa (300+, na prośbę gui; ADR 0042): VMM jednej mikro-maszyny KVM — /dev/kvm, jądro i obraz strefy od
       nadzorcy, jądro strefy (jadro/strefa.config) startuje bez firmware, urządzenia virtio-mmio, okno w ramce ekranu
```
Szczegóły dróg przez cały system (pełny tekst: `docs/ARCHITEKTURA.md`, „Najważniejsze mechanizmy”):
- **Modularne jądro i `sterowniki.img`** (ADR 0134): podpisane moduły sterowników sprzętu (`.ko`) i `firmware/` w miejscu
  A/B pod dm-verity, izolowany `ladowacz` (UID 116), hotplug wstrzymany przy blokadzie i na ekranie hasła —
  `docs/komponenty/ladowacz.md`, `jadro.md`.
- **Strefy i obraz przeglądarki** (ADR 0042, 0050): obraz bazowy + warstwa aplikacji poza rdzeniem, w miejscu A/B, pod
  dm-verity; VMM dostaje je od nadzorcy jako deskryptory — `docs/komponenty/strefa.md`.
- **Aplikacje ze Sklepu** (ADR 0064, 0066, 0094): wiersz `K1_STREFY` z `zrodlo` = `SKLEP`, warstwa w skarbcu, własna wersja
  w `strefy/sklep.txt`, katalog w wydaniu `k1-sklep`, robot aplikacji — `docs/komponenty/sklep.md`, `robot.md`.
- **Szybka grafika i filmy kartą** (ADR 0049, 0063, 0079): Mesa w strefie → VMM → pośrednik → karta —
  `docs/komponenty/szybka-grafika.md`; sieć stref (Raptor Bridge) — `docs/komponenty/raptor-bridge.md`.
- **Pamięć komputera** (ADR 0044, 0137, 0139): nadzorca dzieli ją co sekundę według planu, pierwszeństwo ma to, co widać — `docs/komponenty/pamiec.md`.
- **Instalacja i pełne ISO** (ADR 0135, 0136): próba dysku przed czyszczeniem, sprawdzony zapis, system w obu miejscach A/B; płyta niesie tę samą
  partycję K1-EFI co pendrive — `docs/komponenty/instalator.md`.
- **Aktualizacje** (ADR 0021, 0022, 0046, 0056): podpisany manifest, miejsca A/B w K1-EFI, próba i zatwierdzenie,
  ogłoszenie z czasem serwera, zwłoka 20 minut — `docs/komponenty/aktualizacja.md`, `instalator.md`.
- **Klucz K1 przy pierwszym starcie z Secure Boot** (ADR 0108): karta w GRUB-ie → MokManager — `docs/komponenty/instalator.md`.
- **Uśpienie** (ADR 0109): nadzorca → ciemny ekran → S3 albo S0ix → budzik baterii → blokada — `docs/komponenty/nadzorca.md`.
- **Tryb ratunkowy, TPM, SBAT** (ADR 0057, 0058), **obraz wydania** (ADR 0059: `console=ttynull`, kopia testowa
  `k1-test.efi`), **mapa dysku i wpis startowy** (ADR 0072) — `docs/komponenty/ratunek.md`, `instalator.md`.

**System plików po starcie** (ADR 0004): `/` — tmpfs tylko do odczytu z trzema katalogami: `rdzen`
(SquashFS ro, nosuid, nodev; w nim `init`, `system/`, `aplikacje/`, `jadro/{dev,proc,sys,sterowniki}` oraz
`/rdzen/jadro/sterowniki.skrot`), `aplikacje` (pusty; ADR 0064), `dane_uzytkownika` (tmpfs noexec — dane tymczasowe). Trwałe dane są w **skarbcu**
(partycja GPT „K1-DANE”, własny format, Monocypher; ADR 0015), nie w systemie plików. `/proc` ma
`hidepid=invisible,subset=pid`. Nie używaj ścieżek `/dev`, `/proc`, `/sys`, `/tmp`, `/etc`.

**Sprzęt używany do testów:** ThinkPad X230 (8 GB, SATA/AHCI, PS/2, EHCI+xHCI, Intel HD 4000 — przez i915,
TPM 1.2; kabel: Intel 82579LM, `e1000e`) i Lenovo IdeaPad 110-15ISK (Skylake, tylko xHCI, Intel HD 520;
kabel 10/100 i Wi-Fi Qualcomm Atheros — ath10k; Ustawienia → Sieć pokazują identyfikatory kart), jedno konto na komputer.
Od 0.14.8 też ASUS ROG Zephyrus G14 2022 (Ryzen 7 6800HS, Radeon 680M + RX 6700S — amdgpu, dwie karty;
gładzik I2C, Wi-Fi MediaTek MT7922, ALC289; obok Windowsa). X230 to maszyna testowa — szybka grafika i gry celują w nowszy sprzęt. Sterowniki — zawsze z jądra, nie własne (D0).

## 3. Mapa kodu

Jeden wiersz na katalog; każdy moduł — `docs/MAPA-KODU.md` (nowy plik `.c` = wpis tam); opis usługi albo aplikacji (cel, granica
zaufania, uprawnienia, kanały, komunikaty, testy) — `docs/komponenty/<nazwa>.md`.

| Kod | W obrazie | Rola | Opis |
|---|---|---|---|
| `src/initramfs/` | `/init` | montuje rdzeń (SquashFS + dm-verity), przełącza korzeń | `initramfs.md` |
| `src/init/` | `/rdzen/init` | PID 1: sysctl, montowania, sieroty, sygnały, wyłączanie | `init.md` |
| `src/nadzorca/` | `system/nadzorca` | usługi i aplikacje z tabel `K1_SYSTEM`/`K1_APLIKACJE` (`uslugi.c`), klatki (`profile.c`), kanały (`kanaly.h`), urządzenia, sieć i Wi-Fi, aktualizacje, rozruch A/B, tryb ratunkowy, TPM, uśpienie, strefy, Sklep, raport — jeden moduł na sprawę | `nadzorca.md` (tabela modułów) |
| `src/ladowacz/` | `system/ladowacz` | montuje `sterowniki.img` (dm-verity) i ładuje podpisane moduły jądra na zlecenie nadzorcy (UID 116, tylko `CAP_SYS_MODULE`, Landlock, seccomp; ADR 0134) | `ladowacz.md` |
| `src/wejscie/` | `system/wejscie` | klawiatura, mysz, kółko, touchpad (`touchpad.c`) | `wejscie.md` |
| `src/ekran/`, `src/grafika/` | `system/ekran` | DRM/KMS, składanie okien, kursor, skala (`skala.c`, `k1_skala.c`), Ctrl+Alt+Del, opis ekranu dla testów, rozmiar i pełny ekran okien stref, przeciąganie, schowek | `ekran.md` |
| `src/gui/` | `system/gui` | pulpit: ikony, paski, menu Start, menu kontekstowe, okienka (sesje, hasło, „Mało pamięci”, „rysuje procesorem”), Alt+Tab | `gui.md` |
| `src/logowanie/` | `system/logowanie` | ekran hasła przy starcie, ekran ratunkowy | `logowanie.md`, `ratunek.md` |
| `src/skarbiec/` | `system/skarbiec` | jedyny właściciel K1-DANE: szyfrowany magazyn, pliki, foldery, Kosz, dyski stref, obrazy aplikacji | `skarbiec.md` |
| `src/instalator/` | `system/instalator` | zapis K1 na dysk (GPT), pliki startowe, aktualizacje z pendrive'a i przez sieć, mapa dysków, raport na pendrive | `instalator.md`, `aktualizacja.md` |
| `src/strefa/` | `system/strefa` + obraz strefy | VMM KVM (virtio: dysk, wejście, GPU 2D/3D, dźwięk, vsock, balon; połączenia stron) i programy w strefie: `gosc/`, `kompozytor/`, `przekaznik/`, `agent/`, `gosc/va/` | `strefa.md` (VMM), `strefa-srodek.md` (programy w strefie), `strefa-komunikaty.md`, `szybka-grafika.md`, `raptor-bridge.md` |
| `src/lacznik/` | `system/lacznik` | czyta za VMM prośby stron o połączenie i odpowiedzi DNS; jeden proces na strefę | `lacznik.md`, `raptor-bridge.md` |
| `src/siec/` | `system/siec` | DHCP, zegar z internetu, Wi-Fi WPA2 (gniazda i karty otwiera nadzorca) | `siec.md` |
| `src/filmy/` | `system/filmy` | dekoder filmów kartą Intela (VA-API) dla stref | `filmy.md` |
| `src/posrednik/` | `system/posrednik` | pośrednik grafiki: native context i915 i amdgpu dla stref | `posrednik.md` |
| `src/dzwiek/` | `system/dzwiek` | jedyny proces z kartą dźwiękową: mieszanie, głośność, mikrofon, korektor, dźwięk przestrzenny | `dzwiek.md` |
| `src/bluetooth/` | `system/bluetooth` | parowanie i urządzenia Bluetooth: klawiatury, myszy, dźwięk SBC do słuchawek | `bluetooth.md` |
| `src/czytnik/`, `src/pisarz/` | `system/czytnik`, `system/pisarz` | pendrive: odczyt (FAT, exFAT, NTFS); zapis po geście użytkownika (FAT16, FAT32, exFAT) | `czytnik.md`, `pisarz.md` |
| `src/zwiadowca/` | `system/zwiadowca` | czyta za nadzorcę K1-EFI, tablice partycji i wpisy UEFI; jeden proces na pytanie | `zwiadowca.md` |
| `src/dekoder/`, `src/dekoder_muzyki/` | `system/dekoder…` | jednorazowe procesy: obraz → piksele, plik muzyki → opis albo próbki | `dekoder.md`, `dekoder_muzyki.md` |
| `src/aplikacje/<program>/` | `aplikacje/<program>` | Zegar, Notatki, Ustawienia, Zasoby, Instalator, Kalkulator, Pliki, Wybór pliku, Podgląd, Muzyka, Sklep | `aplikacje.md` (wspólne i małe okna), `ustawienia.md`, `zasoby.md`, `pliki.md`, `sklep.md` |
| `jezyki/` | tabela w każdym programie | angielskie teksty dla użytkownika (`scripts/jezyki.py`) | `jezyki.md` |
| `src/przybornik/` | (linkowane) | okno aplikacji, rysowanie, ikony `K1_IK_*`, tekst, menu, przeciąganie, zaznaczanie, listy | `aplikacje.md` |
| `src/wspolne/` | (linkowane) | tabele (`k1_uslugi.h`: usługi, aplikacje, strefy), komunikat 32 B i kanały, formaty ze stałym układem, sprawdzanie komunikatów `k1_kom_*.c` | `docs/MAPA-KODU.md` |
| `src/zewnetrzne/` | (linkowane) | jedyne obce biblioteki (Monocypher, Wuffs, fortify-headers, libva + i965 + libdrm, dekodery muzyki) | `docs/ZALEZNOSCI.md` |
| `jadro/`, `musl/` | `k1.efi`, każdy program | fragmenty konfiguracji jądra K1 i strefy, listy odrzuconych opcji, pliki kart; musl z łatkami | `jadro.md`, `jadro/README.md`, `musl/README.md` |
| `strefy/` | obrazy stref | tabele pakietów stref, wersje aplikacji ze Sklepu (`sklep.txt`) | `strefa.md`, `sklep.md`, `strefy/README.md` |
| `narzedzia/` | (host) | czcionki, ekran startowy GRUB-a, podpis, klucz Secure Boot, klucz i indeks modułów, narzędzie wydania | `docs/ARCHITEKTURA.md` |
| `testy/` | — | host i fuzzing, program testowy w systemie, `qemu/k1qemu.py`, stanowisko, zrzuty wzorcowe | `docs/TESTY.md` |
| `scripts/`, `.github/workflows/` | — | budowa, testy, sprawdzenia, roboci, wydania, Sklep | `docs/ARCHITEKTURA.md`, `robot.md` |

## 4. Niezmienniki — nie wolno złamać

Każdego pilnuje test. Zmiana któregokolwiek = zmiana architektury → ADR i decyzja właściciela.

1. **Nic nie jest jednocześnie zapisywalne i wykonywalne.** Korzeń i `/rdzen` ro, zapis tylko w noexec,
   `vm.memfd_noexec=2`, bez `BINFMT_SCRIPT` (`#!`) i `binfmt_misc`. Dlatego żadnego JIT w świecie natywnym.
2. **Brak powłoki, terminali i interpreterów:** bez `/bin/sh`, getty, VT, pty/devpts, SysRq. Log tylko
   jednokierunkowo na port szeregowy — i tylko w testach (`jadro/cmdline`, `k1-test.efi`); wydanie
   (ADR 0059) ma `console=ttynull` (`jadro/cmdline-wydanie`): log w pamięci nadzorcy, raport na pendrive.
3. **Jądro tylko przez fragment** `jadro/k1.config` na `allnoconfig`, każda linia z komentarzem. Moduły tylko
   podpisane kluczem wydania (`CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_STRICT_MODULE_RWX=y`, `CONFIG_MODULE_UNLOAD=n`,
   ADR 0134), z obrazu `sterowniki.img` (dm-verity), ładowane wyłącznie przez izolowany proces `ladowacz` (nadzorca
   bez `CAP_SYS_MODULE`). Bez swapu, hibernacji, io_uring, BPF, userfaultfd, kexec, 32-bit, IPv6 i zapory (ADR 0039:
   tylko IPv4, gniazdo sieciowe otwiera tylko nadzorca, jądro nie wysyła ICMP — sysctl w init); lockdown confidentiality,
   Landlock, Yama.
4. **Programy: statyczne PIE z flagami SPEC §11** (`-Werror`), sprawdzane przez `scripts/sprawdz-binaria.sh`.
   Nasz musl 1.2.5 (`musl/`: suma, podpis PGP, łatki; `scripts/zbuduj-musl.sh` → `build/musl`) i
   `_FORTIFY_SOURCE=3` z fortify-headers (`src/zewnetrzne/fortify-headers`) — przepełnienie = SIGILL (pułapka `ud2`).
   Obca biblioteka tylko z wpisem i uzasadnieniem w `docs/ZALEZNOSCI.md` (np. grafika bez libdrm — ioctl
   z nagłówków UAPI w `build/naglowki`).
5. **PID 1 nie wychodzi sam z siebie** — błąd krytyczny → `k1_awaria()` (komunikat; ADR 0059 **ekran
   awarii**: log jądra wyczyszczony, opis po polsku bez polskich liter w `/dev/kmsg`, koniec PID 1 → panika jądra rysuje go
   — `DRM_PANIC` — do `panic=60`, potem restart). Usługa przy błędzie → `k1_koniec()`; awaria
   usługi nie zatrzymuje systemu.
6. **Każdy komunikat sprawdzany pole po polu przez odbiorcę** (wersja, typ, długość, zakresy, zarezerwowane = 0),
   z testami i fuzzingiem. Odbiór przez `k1_odbierz_komunikat()`. Kanał od nadzorcy to zawsze fd 3.
7. **Jeden właściciel zasobu i klatka dla każdego:** tylko `ekran` steruje obrazem (węzeł card karty, DRM master;
   ADR 0049: węzeł render karty i915 otwiera nadzorca tylko dla dekodera filmów `filmy` i
   pośrednika grafiki `posrednik`, każdego jednego na strefę — nigdy dla ekranu, aplikacji ani VMM-a), tylko `wejscie`
   urządzeń wejścia (wyjątek ADR 0109: przycisk zasilania, uśpienia i pokrywę — urządzenia bez żadnej litery — czyta nadzorca), tylko `skarbiec` partycji K1-DANE; urządzenia otwiera nadzorca i przekazuje deskryptory.
   Klatka (ADR 0007): własny UID, 0 capabilities, NO_NEW_PRIVS, Landlock bez ścieżek, seccomp z białą listą
   (kod wyjścia 159 = zabronione wywołanie), cgroup. Nowe wywołanie jądra = wpis w `src/nadzorca/profile.c`
   z uzasadnieniem. Odbiorca sprawdza UID nadawcy (`SO_PASSCRED`). **Aplikacje nie dostają ścieżek** —
   tylko kanały i deskryptory.
8. **Żadnych sekretów, haseł, treści ani kodów klawiszy w logach** (najwyżej liczniki, ≤ 2 wpisy/s).
9. **Powtarzalny build:** `SOURCE_DATE_EPOCH`, `-frandom-seed`, stałe dane budowy jądra, bez `__DATE__`
   i losowości (`scripts/sprawdz-powtarzalnosc.sh`).
10. **Fail closed:** nieudane ustawienie bezpieczeństwa (sysctl, montowanie, sprawdzenie rdzenia) zatrzymuje start.

Sekrety i klucze — „Bezpieczeństwo” wyżej.

## 5. Czytelność

Zasady (limity 600/80, dziel przed rozbudową, wiersz w tabeli, słownik, tymczasowe z terminem, porządki co MINOR,
dokumenty opisują stan) — „Czytelność” na początku pliku; przed commitem `python3 -I scripts/sprawdz-czytelnosc.py`.

## 6. Przepisy

**Tekst w dwóch językach** (ADR 0100; całość: `docs/komponenty/jezyki.md`) — każdy tekst, który widzi użytkownik:
1. W kodzie po polsku: `T("Menu Start")` w wyrażeniu; `TS("…")` w stałej tabeli i `k1_t(…)` przy rysowaniu; `TK("komputer", "Wyłącz")`,
   gdy ten sam polski tekst ma gdzie indziej inny angielski; rzeczownik po liczbie — `k1_odmiana`; liczby i daty — `k1_liczba.h`,
   `k1_data.h`. Kolumny tytułów i opisów w `k1_uslugi.h` — bez niczego: sprawdzanie zna je samo.
2. Para w `jezyki/angielski/<część>.txt`: `"polski" = "angielski"` (`python3 -I scripts/jezyki.py brakuje` daje gotowe wiersze). Nazwy pojęć
   jak w `docs/SLOWNIK.md`, „Angielskie nazwy”.
3. Bez `T` zostają: `k1_log`, nazwy dla testów (`k1_el` — test po angielsku dalej klika „Ustawienia”), nazwy programów i części.
   Napis, który tylko wygląda na tekst: `/* k1: bez tłumaczenia — <powód> */`. Tekst użytkownika nigdy nie idzie przez `k1_t`.
4. Układ okna liczony z szerokości tekstu trzeba policzyć od nowa po zmianie języka (przybornik rysuje okno od nowa sam).
5. `scripts/test-jezyk.sh` — obejrzyj zrzut po angielsku.

**Nowa aplikacja** (wzór: `src/aplikacje/kalkulator/`):
1. Jeden wiersz `X(...)` w `K1_APLIKACJE` (`src/wspolne/k1_uslugi.h`): numer, profil, UID, program, tag,
   tytuł, opis w menu Start, ikona, czy na pasku i pulpicie przy pierwszym starcie, kanały od nadzorcy (`()` — żadnych). Numery się nie zmieniają (profil = właściciel danych w skarbcu).
2. Katalog `src/aplikacje/<program>/`: `main.c` ze `struct k1_apl` + funkcje zwrotne i `k1_apl_uruchom()`;
   każdy `.c` w katalogu się kompiluje.
3. Z listy wynika samo: usługa i klatka w nadzorcy, menu i pasek, nazwa okna, Zasoby, obraz, spis w testach.
4. Ręcznie: ikona `K1_IK_*` w `k1_rysuj.c`, scenariusz w `test-m4.sh`, opis w `docs/komponenty/aplikacje.md`, pojęcia
   w słowniku. Teksty w obu językach (tytuł i opis z wiersza też — para w `jezyki/angielski/`), okno i jego zakładki
   w `scripts/test-jezyk.sh`. **Opis ekranu** (ADR 0045): przyciski, menu i segmenty przybornika trafiają do opisu same; własne
   elementy (sekcje, kafelki) zgłoś `k1_el(K1_EL_…, "nazwa K1", x, y, w, h, stan)` tam, gdzie je rysujesz — test klika
   `q.klik_w("<tytuł okna>", "<nazwa>")`. Nigdy tekst użytkownika, nazwa pliku ani sesji (wtedy „plik N”, „sesja N”).
   **Zrzut wzorcowy**: `q.wzorzec("<okno>-jasny", "<tytuł>")` i `-ciemny` w `test-wzorce.sh`; liczby, czas,
   wykresy — `k1_el(K1_EL_ZMIENNE, "nazwa K1", …)`; pierwszy przebieg daje obraz „po” — właściciel go ogląda, potem
   `scripts/przyjmij-wzorce.sh` (D3).
5. Dane spoza okna — kanał w ostatniej kolumnie wiersza (`(KANAL_ZASOBOW)`; nazwy w `src/nadzorca/kanaly.h`, nowy
   kanał = linia tam + moduł nadzorcy, który go obsługuje; wzór: Zasoby, fd 4). Nigdy ścieżki.
Gotowe części przybornika: `k1_przycisk`, `k1_pole_klawisz`, `k1_menu` (menu pod prawym przyciskiem), `k1_przeciaganie`
(tabela reguł przeciągania, okienko pytania, karteczka i znak przy kursorze), `k1_zaznaczenie` (wiele zaznaczonych),
`k1_liczba.h` (też `k1_odmiana`: „1 plik / 3 pliki / 5 plików”), `k1_przewijane` (część okna, która się przewija), `k1_lista` (lista rozwijana: pole, panel z przewijaniem,
wiersze wyszarzone z dopiskiem — Ustawienia → Ekran), kolory `k1_motyw` / `K1_*` (`k1_grafika.h`).
Ctrl/Shift przy kliknięciu: `apl.mody` (ekran podaje je w `WSKAZNIK` e).

**Nowa aplikacja ze Sklepu** (ADR 0064, 0070, 0094, 0097) — przychodzi z wydaniem K1, jej kolejne wersje już nie.
O aplikacji decyduje właściciel. `python3 -I scripts/sprawdz-aplikacje.py` po pierwszym kroku mówi, czego jeszcze brakuje
i gdzie to dopisać (woła go też `sprawdz-czytelnosc.py`); cały przepis przechodzi `testy/host/test_aplikacje_sklepu.sh`:
1. Wiersz w `K1_STREFY` (`src/wspolne/k1_uslugi.h`) z kolumną `zrodlo` = `SKLEP`: numer strefy, profil (liczba: ile daje
   `K1_PROFIL_NASTEPNY` — inną odrzuci budowa), UID (następny 3xx), obraz, tytuł, pamięć, procesory, kolor, zgody
   (`K1_ZGODY` — tylko te, których aplikacja potrzebuje), opis w Sklepie. Numery się nie zmieniają; profile i UID-y jej
   dekodera i pośrednika liczą się same.
2. Ikona — znak producenta: wiersz w tabeli `znaki` (`src/przybornik/k1_ikony.c`) i `K1_IK_*` (`src/wspolne/k1_ikony.h`);
   biały znak w kole w kolorze strefy rysuje się sam (`k1_ikona_w_kole`, `ikona_pozycji` w gui).
3. Warstwa: korzenie pakietów w `APLIKACJE` (`scripts/odswiez-strefe.py`; czego nie chcemy — `POMIN_APL`), tabela
   `strefy/<obraz>.txt` (`odswiez-strefe.py --tylko-aplikacje`) i wiersz w `strefy/sklep.txt`
   (`scripts/wersje-aplikacji.py --nowa <obraz> 1.0.0`). **Język** (ADR 0103): aplikacja, która ma oba języki w sobie, dostaje
   język systemu sama (`LANGUAGE`, w Chromium też `--lang`). Gdy angielska wersja to inne pakiety — druga lista korzeni
   w `APLIKACJE_EN` i tabela `strefy/<obraz>-en.txt`; numer wersji jeden, K1 pobiera warstwę swojego języka.
4. Program — wiersz `K1_APL_STREFY` (`src/strefa/gosc/aplikacja.h`): skąd jest (`WARSTWA` — z pakietów Debiana, cała ścieżka
   w obrazie, wzór: aplikacja próbna; `PACZKA` — od producenta, gdy Debian go nie ma, z drugim wierszem
   w `K1_APL_PACZKI`: skąd wiadomo, która jest najnowsza — `PRZEKIEROWANIE`, wzór: Discord, albo `SPIS_APT`, jego repozytorium Debiana,
   wzór: Spotify — adres, hosty, nazwa, folder, limity), silnik (`CHROMIUM` z jego argumentami albo `ZWYKLY`), plik
   ustawień K1, czas na zamknięcie, ukryty pasek.
5. Test `scripts/test-<obraz>.sh` (poza kompletem; wzór: `test-discord.sh`, katalog testowy `sklep-test-<obraz>.bin` robi
   budowa), opis w `docs/komponenty/sklep.md`, wygląd w `docs/WYGLAD.md`, słownik; opis w Sklepie w obu językach.
Potem: nowe wersje pakietów daje robot aplikacji (bez wydania K1); większą wersję podnosi człowiek —
`wersje-aplikacji.py --nowa <obraz> X.Y.Z` w PR-ze do `beta`, katalog Bety robi „Store apps”. Zmiana po stronie K1
(VMM, `gosc`, kompozytor, przekaźnik — są w obrazie bazowym i w `system/`) zawsze idzie z wydaniem K1.

**Nowa usługa systemowa** (wzór: `siec`) — jeden wiersz w tabeli:
1. Wiersz w `K1_SYSTEM` (`src/wspolne/k1_uslugi.h`): nazwa, profil, UID, program, nazwa w Zasobach, kiedy startuje
   (`PRZY_STARCIE` — i ponownie po awarii — albo `NA_PROSBE` przez swój moduł), rola przy ekranie (`BRAK`, gdy nie ma
   okna) i kanały od nadzorcy po kolei od fd 3 (u klienta ekranu od fd 4), np. `(KANAL_SIECI)`. Z wiersza wynika:
   `uslugi[]` (start, restart, kanały), nazwa i UID klatki, Zasoby, spis programów i plików obrazu
   (`scripts/uslugi-systemu.sh`), `t_inventory`.
2. Klatka `KLATKA_<NAZWA>` w `src/nadzorca/profile.c` — wywołania poza bazą i limity, każde z uzasadnieniem
   (bez niej nadzorca się nie zbuduje). Nowy kanał: linia `KANAL_*` w `src/nadzorca/kanaly.h` + moduł nadzorcy, który
   go obsługuje (jego koniec, wpis w pętli `main.c`). Szczególne sprzątanie po końcu usługi — `po_koncu()` w `uslugi.c`.
3. `src/<nazwa>/main.c`: komentarz na górze (zadanie, granica zaufania, etap); pierwsza linia `main()` —
   `k1_klatka_w_usludze(TAG)`; log `K1-<NAZWA>`; kanały na fd jak w wierszu. `Makefile` — tylko reguła budowy programu.
4. Testy w systemie: klatka (`t_klatki`), próba w klatce (`t_proby`), sprawdzenia funkcjonalne i **negatywne**.
   Scenariusz QEMU, jeśli potrzebny.
5. `docs/komponenty/<nazwa>.md` (sprawdza `sprawdz-czytelnosc.py`), wiersz w tabeli `docs/komponenty/nadzorca.md`, ADR
   jeśli zmienia architekturę, `docs/RYZYKA.md`, słownik.

**Nowy komunikat albo kanał:** typ w `k1_komunikat.h` z kierunkiem i zakresami pól (następny wolny numer od 256 —
podnieś `K1_KOM_TYP_MAKS`; nie dokładaj znaczeń istniejącym typom po polu `obiekt`), sprawdzanie w pliku swojej grupy
`src/wspolne/k1_kom_<kanał>.c` (nowa grupa — nowy plik i jedno wywołanie w `sprawdz_typ`, `k1_komunikat.c`); dla nowego formatu —
nagłówek w `src/wspolne/` ze stałym układem (`_Static_assert` na rozmiar i przesunięcia), sprawdzanie bez
założeń o wyrównaniu (`memcpy`), test `testy/host/test_*.c` (ASan/UBSan), fuzzing `testy/host/fuzz_*.c`
(lista `FUZZ` w `Makefile`) i test negatywny w systemie (jak `t_malicious_ipc`). Opis w dokumencie komponentu.

**Opcja jądra:** znajdź w `build/zrodla/linux-*/**/Kconfig*` (`depends on`, `select`), dopisz do
`jadro/k1.config` z komentarzem po co (i usuń ją z `jadro/k1-odrzucone.txt`, jeśli tam jest — listy „świadomie nie chcemy”
dla robota, T19 ADR 0047; zmienia je tylko człowiek); ręczna zmiana `jadro/wersja.env` tylko w kroku planu albo gdy robot
nie umie (Issue „robot”); `scripts/zbuduj-jadro.sh` przerwie, jeśli nie weszła; przy
wzmocnieniach `scripts/sprawdz-kspp.sh`; odstępstwa w `docs/komponenty/jadro.md`. Nowa wersja jądra:
`jadro/README.md`. Pamiętaj: `allnoconfig` wyłącza też opcje „default y” za `if EXPERT` (MTRR, PAT, ACPI_EC).

**Wygląd:** decyduje właściciel — najpierw **szkice do wyboru**, potem implementacja. Tapety na hoście
(`make build/obj/podglad_grafiki`, `podglad_grafiki W H -1 -1 0 WARIANT` → PPM → `python3 -I scripts/ppm-na-png.py`),
pulpit w QEMU + `scripts/zrzut-ekranu.sh`; zrzuty pokazuj właścicielowi (`SendUserFile` / artefakt), ustalenia zapisuj w `docs/WYGLAD.md`.
Styl: minimalistyczno-ciepły (Claude/Anthropic), neutralne tła, jeden akcent (terakota), siatka 4 px, IBM Plex
Sans/Serif, ikony liniowe; pulpit jak w Windows 11 (pasek na dole, wyśrodkowany), ale w stylu K1.

**Skala interfejsu (ADR 0089, od 0.21.0):** K1 rysuje w skali 75, 100, 125 albo 150 %, jednej dla całego ekranu —
domyślnie automatycznej z gęstości ekranu (`K1_UST_SKALA_AUTO` od ekranu, 100–150 %), albo wybranej w Ustawieniach → Ekran
(`K1_UST_SKALA`, zapis `K1U5` w skarbcu). Krok, przy którym ekran w pikselach interfejsu ma mniej niż 1024 × 640, się nie
mieści (`k1_skala_miesci`) — ekran bierze niższy (**skala obowiązująca**, `K1_UST_SKALA_EKRANU`). Wymiary w kodzie
aplikacji, powłoki (gui) i ekranu hasła to **piksele interfejsu** — piszesz je jak przy 100 % (siatka 4 px), a przybornik
(`k1_rysuj`, `k1_tekst`, okno `k1_aplikacja`, kliknięcia przez `k1_punkt_interfejsu`) przelicza je sam: nie mnóż ręcznie
i nie zakładaj, że powierzchnia ma tyle pikseli, ile okno pikseli interfejsu. Ekran składa w pikselach ekranu: własny
element rysuj funkcją `rysuj_elementu` przez `element_rysuj` / `element_pasy` (`src/ekran/skala.c`), położenia licz
`na_ekran()`. VMM strefy i program testowy pracują w pikselach ekranu (skala procesu 100), opis ekranu dla testów też.
Nowe okno albo element sprawdź przy 150 % w `scripts/test-skala.sh` (dysk-znak `k1-test-opis-s<skala>`); przy 100 % wygląd
zostaje co do piksela (pilnują zrzuty wzorcowe; okna w 125 i 150 % — trzeci przebieg `test-wzorce.sh`, ekran 1920 × 1200).
QEMU podaje w EDID ok. 100 ppi, więc w testach automat daje 100 %; inną skalę test wybiera w Ustawieniach
(`q.wybierz_z_listy("Ustawienia", "Skala", "125 %")` — `test-m4`, `test-wzorce`) albo dyskiem-znakiem.

## 7. Testy

| Warstwa | Jak | Co |
|---|---|---|
| host | `make testy-host`, `make fuzz` | parsery, formaty, logika (ASan/UBSan, libFuzzer); sprawdzaj zachowanie, nie powtarzaj wzorów z kodu |
| w systemie | `testy/system/` → `/rdzen/system/test-systemu` | obraz testowy = produkcyjny + program testowy; wynik `K1-TEST: WYNIK: OK (n/n)`; klatki, próby, złośliwe komunikaty |
| QEMU z zewnątrz | `scripts/test-*.sh` — jeden skrypt na część (mapa „która część — który skrypt” w `docs/TESTY.md`) na `testy/qemu/k1qemu.py` | start i błędy startu, pulpit i aplikacje, zrzuty wzorcowe, skala interfejsu (`test-skala.sh`), język angielski (`test-jezyk.sh`), ekran powitalny (`test-powitanie.sh`), USB, instalator i aktualizacje (z pendrive'a i przez sieć), Secure Boot, Pliki, pendrive, skarbiec, sieć, Wi-Fi (`mac80211_hwsim`), strefa próbna, Raptor Bridge |
| aplikacja ze Sklepu | `scripts/test-<aplikacja>.sh` (np. `test-discord.sh`) | **poza kompletem** (decyzja właściciela 2026-12-02): uruchamiasz go, gdy pracujesz nad tą aplikacją; nie w `testy.sh` ani w CI; przed wydaniem, które zmienia Discorda albo strefy — też prawdziwy Discord na stanowisku (decyzja właściciela 2026-12-12, `docs/TESTY.md`) |
| wszystko | `scripts/testy.sh` | to samo uruchamia CI (z KVM po tyle naraz, ile procesorów — `K1_TESTY_NARAZ`; nigdy wszystkie naraz, decyzja właściciela 2026-11-22) — przed scaleniem: CI na PR-ze (§9) |

- **Po nazwach (ADR 0045):** pulpit i okna K1 — obraz testowy z dyskiem `k1-test-opis` (wzór: `test-m4`, przebieg
  `pulpit`), `q.klik_w("Menu Start", "Notatki")`, `q.czekaj_na_element(okno, nazwa)`; położenia z logu tylko tam, gdzie
  opisu nie ma (`docs/TESTY.md`). Rola `TEST` i `OPIS_PYTANIE` tylko w ekranie i testach (pilnuje `sprawdz-czytelnosc`).
- **Zrzuty wzorcowe (D3/D4):** `test-wzorce.sh` porównuje okna K1 co do piksela z `testy/wzorce/*.png`
  (`q.wzorzec(...)`, `testy/qemu/k1wzorce.py`); różnica → `build/testy/wzorce/<nazwa>-przed/-po/-roznica.png` (w CI:
  artefakt z logami). **Wzorce zmieniasz tylko po „OK” właściciela** na obrazy „przed / po” (jeden arkusz: `scripts/arkusz-wzorcow.py`,
  pokaż właścicielowi: `SendUserFile` / artefakt), skryptem
  `scripts/przyjmij-wzorce.sh`, osobnym commitem. Zmienne miejsca (czas, liczby, wersja) — `K1_EL_ZMIENNE` w programie.
- **Test padł w CI:** podsumowanie na końcu logu mówi, co padło i czy pada też samo, bez innych testów obok (`docs/TESTY.md`, „Gdy test
  padnie w CI”). „Sam przechodzi” nie znaczy „nic się nie stało” — bywa wyścigiem w K1; testu nie powtarza się aż do zielonego.
- **Bez stałych pauz:** `Maszyna.czekaj`/`czekaj_na` na log, `klik` czeka na potwierdzenie ekranu, `przeciagnij`
  (wciśnięcie, kilka ruchów, puszczenie), `klik_z("ctrl", x, y)` (klawisz najpierw, potem ruch i klik), `klawisze(("alt", 1), ("tab", 1), …)` (klawisze po kolei przez QMP — `sendkey` nie przytrzyma Alt przy kilku Tab),
  `zrzut(nazwa, gdy=…)` na stan ekranu, `cisza(wzór, s)` na „nic się nie dzieje”. Żadnego `time.sleep`.
- Ekran loguje kursor i lewy przycisk najwyżej 2×/s: podwójne kliknięcie — `Maszyna.dwuklik` (oba kliknięcia
  jednym poleceniem monitora), prawy przycisk — `prawy_klik` (potem czekaj na „menu kontekstowe”).
- Kanał testowy (fd 3 programu testowego): `TEST_POLACZ` (kanał do ekranu z dowolną rolą), `TEST_PROBA`
  (program testowy w klatce usługi), `URUCHOM` (aplikacja).
- Dyski w teście w systemie: `SPRZET_TEST` w `test-m1.sh` (obrazy `sfdisk`). Nowy obraz rdzenia w teście —
  zawsze z `verity` i skrótem (`scripts/wspolne.sh`). W `test-m6` psuj wolne miejsce w wewnętrznym FAT,
  nie miejsce A (z niego startuje).
- **Nie edytuj skryptów ani kodu, gdy testy działają w tle** — powłoka czyta skrypt w trakcie.
- Niestabilny test: najpierw szukaj błędu w harnessie, potem w systemie — nigdy go nie ignoruj ani nie wyłączaj.
- **Dziwny błąd testu, którego nie widać w kodzie K1** (decyzja właściciela 2026-11-15; np. zachowanie obcego programu
  w strefie — Enter w Firefoksie, przewijanie): najwyżej **1–2 próby** wyjaśnienia (log, jeden przebieg z diagnostyką).
  Potem nie szukaj dalej kolejnymi przebiegami CI — **oddaj test właścicielowi**: link do obrazu USB z artefaktu PR-a
  (`k1-<wersja>-obraz`, przebieg CI) i krótka lista „co kliknąć, co powinno się stać”; właściciel uruchamia go
  z pendrive'a na X230 / IdeaPadzie (Secure Boot wyłączony: PR ma klucz na jeden przebieg, ADR 0125). Działa na sprzęcie → test w CI omija to zachowanie, z notatką w skrypcie i w
  `docs/TESTY.md` (wzór: dawny `test-przegladarka.sh` bez Entera — przebiegi 95–103 PR-a Kons-OS#119, cały dzień szukania;
  testu przeglądarki w CI nie ma wcale — decyzja właściciela 2026-11-17, niżej §9).

**Pułapki, które już wystąpiły:** `docs/PULAPKI.md` — jądro 7.x, strefy w emulacji, kompozytor na hoście, przewijanie,
balon i pamięć stref, Wi-Fi, GRUB, TPM, skala, czas lokalny, kanały, QEMU, CI. Przeczytaj sekcję części, nad którą
pracujesz, zanim zaczniesz szukać błędu; nową pułapkę dopisz tam. Najczęstsze:
- ścieżka gniazda monitora QEMU < 108 B — drzewo robocze w długim katalogu psuje wszystkie testy QEMU;
- w kontenerze bez KVM nie rób innych wywołań w trakcie testu QEMU (kontener stoi, maszyna „gubi” kliknięcia), a przed
  nowym przebiegiem sprawdź `pgrep -af qemu` — dwa przebiegi mieszają log;
- czas lokalny tylko `k1_czas_warszawa` (musl czyta `/etc/localtime` — w klatce kod 159);
- `RLIMIT_FSIZE` obejmuje `ftruncate` memfd (SIGXFSZ = 25) — klatka, która pisze memfd, potrzebuje `.rozmiar_pliku`;
- wydajności nie widać w TCG — płynność i pobór mocy sprawdza właściciel na sprzęcie.

## 8. Plan i zasady etapu

**Plan — jedno miejsce (ADR 0035):** stan, mapa drogi i otwarte decyzje — `docs/DO_ZROBIENIA.txt`; kroki bieżącej
wersji — `docs/PLAN-<wersja>.txt` (samodzielny: luki, kroki, decyzje; zakres zamrożony, nowe pomysły → „Później”;
numery kroków się nie zmieniają — wyjątek: **wydanie jest zawsze ostatnim krokiem** (decyzja właściciela 2026-11-17),
więc nowy krok dodany do planu bierze numer kroku wydania, a wydanie przesuwa się na koniec, póki się nie zaczęło;
zamknięty plan usuwa się z repozytorium — zostaje w historii git; plany do 0.19.0 są w poprzednim
repozytorium projektu, Conrad3k/Kons-OS). Nie powtarzaj stanu w innych plikach.
Etapy to wersje MINOR z tematem: **0.8 Pliki** → **0.9 Sieć** → **0.10 Strefy** (mikro-maszyny, ramka, przeglądarka,
aktualizacje przez sieć; ADR 0020, 0024, 0025) → **0.11 Pliki ze stref** (ADR 0027) → **0.12 Dźwięk** (ADR 0053) →
**0.13 Bezpieczny start** (recovery, TPM) → **0.14 Aplikacje** (Sklep, Discord; ADR 0064; potem 0.14.8 Uniwersalizm — instalacja obok innych systemów, AMD, gładziki I2C, Wi-Fi) → **0.15–0.18 porządki i usprawnienia** (ADR 0075) → **0.19 Przeprowadzka** do repozytorium Kons-K1-Sovereign (ADR 0085) → **0.21 Skalowanie** interfejsu (ADR 0089) → **0.22 Gałąź Beta** (ADR 0090) → **0.23 Laptop** (jasność, ADR 0092) → **0.24 Zasoby i błędy z GitHuba** (ADR 0093) → **0.25 Wersje aplikacji ze Sklepu** (ADR 0094) → **0.28 Dwa języki** i ekran powitalny (ADR 0100–0103) → **0.29 Spokojny start i sen** (ADR 0108–0111) → **0.30 Gładzik, pendrive'y i dokumenty** (ADR 0113–0117) → **0.31 Bluetooth** (ADR 0127) → **0.32 Powiadomienia** (ADR 0128) → **0.33 Modularność jądra** (ADR 0134) → **0.34 Pewna instalacja, pamięć i sprzęt** (ADR 0135–0139) → do ustalenia → 1.0. Co gotowe, co teraz i który plan jest bieżący — tylko
w `docs/DO_ZROBIENIA.txt` (tu tego nie powtarzamy). ADR-y i zamknięte plany mówią M0…M12 (żywe dokumenty — tylko numery wersji, ADR 0067) — tłumaczenie: tabela w ADR 0035 (M7 = 0.9,
M8 = 0.10, M9 = 0.11, M5.3 Laptop = PATCH w dowolnej wersji) z poprawką ADR 0053 (M10 = 0.13, M12 = 0.14 — od ADR 0064: 0.15, od ADR 0069: 0.16; „0.12” i „0.13”
w dokumentach sprzed 2026-11-22 to Bezpieczny start i Audyt, „0.14” sprzed 2026-11-27 — Audyt).
**Robot a plany:** robot wydaje z `main` codziennie — scalony krok planu musi być gotowy dla użytkownika,
a numer wydania z planu może zająć robot (zasady: `AGENTS.md`, „Robot aktualizacji”; plany, punkt 0 „Robot i wydania”).

**Przepływ plików (ADR 0027):** Pliki K1 to jedyny węzeł; oryginał zawsze w Plikach, strefy dostają kopie;
zgoda = gest użytkownika w interfejsie rysowanym przez K1; pochodzenie zapisane przy pliku.

**Zasady etapu (SPEC §2):** jeden etap naraz, następny dopiero z powtarzalnym testem. **Nie wymyślaj** nazw
wywołań, flag, opcji Kconfig ani zachowań jądra — sprawdzaj w `build/zrodla/`, `build/naglowki/`, man-pages;
niepewność oznaczaj wprost. Statusy: ZAIMPLEMENTOWANE / PRZETESTOWANE (tylko z dowodem) / PLANOWANE.
Konflikt SPEC z Linuksem → najmniejsza bezpieczna korekta, ADR, dopisek w SPEC.

## 9. Wersja, scalanie, CI

- **Przed scaleniem zmian w systemie** — „Środowisko i testy” na początku pliku; do tego `make` bez ostrzeżeń, `sh -n`
  na skryptach, przy zmianach w budowie `scripts/sprawdz-powtarzalnosc.sh` (nie commituj w trakcie — data commita
  wchodzi do buildu); w raporcie wydania lista „co sprawdzić w przeglądarce” dla właściciela (DO_ZROBIENIA, punkt 4).
- **Wersja** (`VERSION`, raz na paczkę; ADR 0035): nowy temat z mapy drogi → MINOR (0.10…), kroki planu
  wersji, poprawki i jądro → PATCH, docs/CI → bez zmiany; **robot** (ADR 0047) wydaje sam tylko PATCH z poprawionym jądrem
  i pakietami przeglądarki — MINOR i kroki planów robią ludzie. Przed scaleniem PR-a ze zmianą `VERSION` zaktualizuj gałąź
  z `main` tuż przed scaleniem: robot wydał w tym czasie → następny numer, wpis CHANGELOG nad wpisem robota; nie
  scalaj, gdy na `main` trwa budowa wydania; przeszkadzający PR robota możesz zamknąć (zrobi nowy jutro); robota wyłącza
  się na czas dużych prac (Actions → Disable workflow + wpis „Tymczasowe” w DO_ZROBIENIA). Wpis ma wiersz
  „Opis w K1:” (ADR 0046, `scripts/opisy-wersji.py`, pilnuje `sprawdz-czytelnosc`); wpis
  w `CHANGELOG.md`. `VERSION`, `CHANGELOG.md` i `DO_ZROBIENIA.txt` zmienia ten, kto robi wydanie. CI trwa ok. 1 h
  (budowa ok. 15 min, z jądrem z pamięci podręcznej; testy ok. 40 min); repo jest publiczne, więc minuty CI są bezpłatne.
  Pobrane pliki (`build/pobrane`, `build/strefa-pakiety`) są w pamięci podręcznej Actions (klucz: tabele pobieranych
  plików) — wolny serwer nie trzyma budowy; każde `curl` ma limit połączenia i zatrzymania (60 s poniżej 2 KB/s).
- **CI na PR-ze:** etykieta `testy` (`gh pr edit --add-label testy` / `issue_write`) — build i testy bez wydania; to jest pełny komplet testów przed
  scaleniem. Wynik: `gh run list` / `actions_list` (`list_workflow_runs`, gałąź PR-a), przy błędzie `gh run view --log-failed` / `get_job_logs`. `workflow_dispatch` daje 403 (w MCP).
  Ponowny przebieg po nowym commicie: `issue_write` z `labels: []` NIE zdejmuje etykiety — zamień na `["feedback"]`, potem
  `["testy"]`. Każda zmiana etykiety to osobny przebieg, a nowszy anuluje starszy (`concurrency`) — liczy się ostatni
  przebieg z zadaniem `k1`; sprawdź, że ruszył i na którym commicie (PR Kons-OS#124: przebiegi 110–112).
- **Gałąź Beta (ADR 0090, aktywna od 0.22.0):** PR-y asystentów idą do `beta`, nie do `main`; sesja zaczyna się od
  synchronizacji (`scripts/synchronizuj-bete.sh <gałąź>`: gałąź robocza od `origin/beta`, `merge origin/main`, konflikty
  `VERSION` i `CHANGELOG.md` — `scripts/scal-galezie.py`); numer
  wersji ze wspólnego licznika obu gałęzi (`scripts/nastepna-wersja.sh`, następny wolny w MINOR); opis każdego PR-a do `beta` ma wiersz „Drzwi w jedną
  stronę: brak / jakie” (nic, czego Główna nie przeczyta — format w skarbcu, K1-EFI, grubenv, generacja, klucze,
  ogłoszenie, katalog). Do `main` tylko: robot, przeniesienie do Głównej na słowo właściciela i pilna poprawka na jego
  wyraźne słowo; wyrzucenie Bety — procedura w ADR 0090 (Z2). **Przeniesienie do Głównej** (PR `beta` → `main`) to
  zawsze jedno wydanie: najnowsza Beta, bez osobnych wydań wcześniejszych (decyzja właściciela 2026-12-22); idzie
  **bez etykiety `testy`** (decyzja właściciela 2026-12-18): wersje Bety przeszły pełne testy na swoich PR-ach i sprawdził
  je właściciel na sprzęcie — scalasz od razu, a `main` po scaleniu sam buduje i wydaje (bez testów, jak zawsze). Gałąź ze
  scaleniem `origin/main` (synchronizacja) i przeniesienie scalasz **zwykłym commitem scalenia, nie squashem** — squash
  gubi w historii, że jedna gałąź ma już drugą, i następna synchronizacja daje konflikty w każdym pliku zmienianym
  po obu stronach (0.23.0). **Główna ma pierwszeństwo przed Betą** (decyzja właściciela 2026-12-18): zanim Beta trafi
  do `main`, dociąga wszystko z `main` (np. wydania robota) — najpierw synchronizacja (`origin/main` przodkiem `beta`,
  `git merge-base --is-ancestor origin/main origin/beta`), konflikt rozstrzygany na rzecz `main` (tabele robota: jądro,
  pakiety stref, aplikacje ze Sklepu — zmiana Bety w nich wraca po nim osobno), dopiero potem PR przeniesienia.
- **Scalanie** (repozytorium publiczne — scalasz sam po zielonych testach): commit po angielsku → `git push -u origin
  <gałąź>` → PR z angielskim tytułem i polską treścią (najpierw co widzi użytkownik, potem technika, `Closes #N`) → **squash z własnym
  `commit_message`**. Tylko docs: `[skip ci]` w tytule commita scalenia. Zmiana w systemie: **bez**
  „[skip ci]” nigdzie w opisie (domyślny opis skleja commity gałęzi — tak przepadło wydanie 0.5.4).
- **Autorem commitów asystenta jest właściciel** (decyzja właściciela 2026-12-23): na początku sesji
  `git config author.name "Konrad Wieczorek"` i `git config author.email "136198981+Conrad3k@users.noreply.github.com"` (adres GitHuba bez
  prywatnej poczty), a asystent jest współautorem w wierszu `Co-Authored-By`. Commity robota zostają commitami robota.
- **Konwencje publicznego repozytorium** (od 0.19.1, ADR 0085): historię, PR-y i wydania czyta każdy — piszemy je rzeczowo.
  Commit: po angielsku, temat w trybie rozkazującym do 72 znaków z obszarem (`sklep: keep the image while the vault is
  locked`, `docs: …`, `ci: …`; wydanie: `K1 0.19.1: <streszczenie>`), pusty wiersz, treść — co i dlaczego; bez nazw modeli,
  numerów czatów i przebiegów prób. **Actions po angielsku** (decyzja właściciela 2026-12-25, od 0.30.0): nazwy workflow,
  przebiegów i kroków, podsumowania i komunikaty, a że przebieg PR-a nosi jego tytuł — też tytuł PR-a; robot tak samo
  (tytuły jego PR-ów, Issue i commitów po angielsku, w treści angielski opis nad polskim; `docs/komponenty/robot.md`).
  PR: treść po polsku, sekcje „Co się zmienia” (dla użytkownika), „Szczegóły techniczne”,
  „Testy” (co uruchomiono, wynik), `Closes #N`. Opis wydania składa `k1.yml` z wpisu wersji w `CHANGELOG.md` (i tabeli
  plików) — wpis to notatka wydania: co się zmieniło dla użytkownika, potem technika, bez historii prób. **Wpis od 0.30.0:**
  po nagłówku wersji angielski opis (streszczenie i sekcje „Added”, „Changed”, „Fixed”, „Removed”), potem nagłówek
  `### Po polsku` i to samo po polsku, z wierszem „Opis w K1:” (`scripts/notatki-wydania.py`, `opisy-wersji.py --sprawdz`;
  robot pisze swoje wpisy tak samo). Zgłoszenia
  i PR-y poprzedniego repozytorium — `Kons-OS#N` (samo `#N` wskazuje to repozytorium).
- **Czekanie na CI:** testy z KVM trwają zwykle ok. 40 min (cały przebieg ok. 1 h; limit kroku testów 60 min). Trwają ponad dwa razy
  dłużej — od razu powiedz właścicielowi, zamiast czekać w ciszy. Logu trwającego zadania API nie daje; artefakt
  z logami pobierasz z `productionresultssa1.blob.core.windows.net` (dozwolony w środowisku od 2026-11-16).
- **Po scaleniu:** na `main` i `beta` CI tylko buduje (bez testów — decyzja właściciela 2026-11-17; testy idą na PR-ze); budowa
  z jądrem od zera ok. 15 min. Padła → `gh run view --log-failed` / `get_job_logs` (`failed_only`) i poprawka (PATCH); przeszła → tag `k1-v<wersja>`
  i wydanie z ISO i obrazem USB (na `beta`: wydanie wstępne „BETA” + aktualizacja `k1-galaz-beta`). Logi testów są na PR-ze: konsola zadania (krok „Logi testów”), podsumowanie, artefakt
  (1 dzień — potem usuwa go workflow „Clean up artifacts”), stare przebiegi — ręcznie „Clean up runs” (`docs/komponenty/sprzatanie.md`), aktywowane przez właściciela repo.

## 10. Właściciel i raport

- Pisze po polsku; kod piszą dla niego asystenci. **Decyzje produktowe** (wygląd, zachowanie, aplikacje) — jego;
  **techniczne** — asystenta, z krótkim uzasadnieniem. Przy rekomendacji: jedna propozycja, nie przegląd wszystkiego.
- Mów o skutkach, nie mechanice; pojęcia ze słownika. Uwagi, których nie robisz od razu → zgłoszenie
  (`gh issue create` / `issue_write`). Przy błędzie dopytaj: wersja, gdzie uruchomione, co widać, czego się spodziewał.
- Zachowaj profesjonalny, ale miły ton. Nie bądź chłodnym, oziębłym naukowcem. 
- **Raport po etapie (SPEC §2.11):** cel, co zrobiono, dowody (log, testy, zrzuty), testy negatywne,
  ograniczenia, statusy, pytania do właściciela; `DO_ZROBIENIA.txt` zaktualizowany; linki pełnym URL-em.
- **Każdy raport o nowej wersji kończ linkami** — dopiero gdy wydanie istnieje (`gh release view` / `get_release_by_tag`):
  `https://github.com/Conrad3k/Kons-K1-Sovereign/releases/download/k1-v<wersja>/k1-<wersja>.iso` i
  `…/k1-<wersja>-usb.img.xz`. Gdy CI jeszcze buduje — napisz to i podaj linki po sprawdzeniu.
