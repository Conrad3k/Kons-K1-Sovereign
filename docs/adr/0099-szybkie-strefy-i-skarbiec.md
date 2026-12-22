# 0099. Szybkie strefy i skarbiec: mniej wyjść z maszyny, potok próśb do karty, pierwszeństwo obrazu i dźwięku

- Status: Przyjęty; wdrażany w 0.27.0
- Data: 2026-12-22
- Dotyczy: ADR 0042 (strefy, T1, T2, T11), ADR 0049 pkt 7 i ADR 0088 (szybka grafika), ADR 0015 (skarbiec), ADR 0007 (klatka
  usługi), ADR 0097 pkt 7–8 (dysk stref); listy odrzuconych opcji jądra (ADR 0047, T19)

## Kontekst
Właściciel poprosił o przegląd wydajności całego systemu — przede wszystkim szybkiej grafiki, sterowników i konfiguracji
jądra — i o odważne przepisanie tego, co jest źle zoptymalizowane. Przegląd kodu wskazał miejsca, w których praca czeka,
zamiast biec:
1. **Każdy odczyt rejestru urządzenia kończył się wyjściem ze strefy do VMM-a.** Najdroższy był rejestr przerwania: gość
   czyta go i potwierdza przy każdym przerwaniu, a jedno wyjście to kilka mikrosekund i dwa przełączenia procesora.
2. **Powiadomienia i przerwania szły na zapas.** Flaga „nie przerywaj” działa tylko, gdy druga strona zdąży ją ustawić;
   virtio ma na to dokładniejszą umowę (EVENT_IDX), której VMM nie znał.
3. **Szybka grafika szła krok po kroku.** VMM wysyłał pośrednikowi jeden strumień próśb i stał, aż pośrednik odpowie; w tym
   czasie następna klatka czekała, chociaż karta była wolna.
4. **Skarbiec szyfrował po jednym bajcie naraz** — cała droga dysku sesji i obrazów aplikacji stała na szyfrze.
5. **Obraz, mysz i dźwięk czekały w tej samej kolejce do procesora** co strona internetowa licząca w tle.
6. **Jądro** było skonfigurowane jak dla serwera albo małego urządzenia: przełączanie dopiero przy powrocie do programu
   (`PREEMPT_LAZY`), bez `JUMP_LABEL`, bez wielopokoleniowej pamięci podręcznej (`LRU_GEN`), jeden bufor rozpakowywania
   SquashFS. Część opcji leżała na liście „świadomie nie chcemy”, chociaż powód już nie istnieje.

## Decyzja
### Strefy (virtio)
1. **Cień rejestrów** (`src/strefa/mmio.c`): strona rejestrów każdego urządzenia to pamięć tylko do odczytu dla gościa
   (`KVM_MEM_READONLY`). Odczyt nie wychodzi z maszyny; zapis — zawsze, i VMM sprawdza go pole po polu jak dotąd. VMM
   zapisuje do cienia tylko to, co gość i tak mógł przeczytać. Stan przerwania mówi „kolejka” zawsze, gdy sterownik
   działa: virtio pozwala gościowi zajrzeć do kolejki na zapas, a sam odczyt jest darmowy.
2. **Potwierdzenie przerwania nic nie robi**, więc połyka je KVM (`KVM_IOEVENTFD` na wartość 1).
3. **EVENT_IDX i tablice pośrednie** (`VIRTIO_RING_F_EVENT_IDX`, `VIRTIO_RING_F_INDIRECT_DESC`, `virtq.c`): każda strona pisze,
   przy którym wpisie chce być obudzona; długa prośba dysku zajmuje jeden wpis kolejki. Tablica pośrednia od gościa ma te same
   granice co zwykły łańcuch, a zagnieżdżona kończy maszynę.
4. **Dysk i karta budzone wprost przez KVM** (`mmio_ops.budzik`): bez pośredniego wątku powiadomień.

### Szybka grafika
5. **Potok próśb** (`gpu_potok.c`, `gpu_kanal.c`): VMM wysyła następne strumienie bez czekania na odpowiedź, najwyżej 64 naraz
   i najwyżej 4 MiB (`K1_POSR_OKNO`); każdy strumień ma w oknie swoje miejsce do czasu odpowiedzi (pole `e` prośby
   `POSR_PROSBY`). Odpowiedzi przychodzą po kolei. Gość dostaje odpowiedź na swoje polecenie po odpowiedzi pośrednika,
   a z płotem — gdy karta skończyła. Pośrednik bez zmian: najpierw kopiuje strumień, potem go sprawdza i wykonuje, po
   kolei.
6. Polecenia, które potrzebują skutku wcześniejszych (koniec kontekstu, mapowanie, obraz), czekają na opróżnienie potoku.
   Pośrednik, który nie odpowiada 10 s na najstarszą prośbę, kończy szybką grafikę tej strefy — jak dotąd.

### Skarbiec
7. **Szyfr wektorowy** (`src/skarbiec/szyfr.c`): XChaCha20-Poly1305 w AVX2 albo SSE2, bajt w bajt zgodny z Monocypherem — format
   skarbca się nie zmienia. Monocypher zostaje wzorcem: wyprowadza klucze, pieczętuje nagłówek, a test porównuje z nim każdą
   długość i każdy wariant. Bez rozgałęzień i tablic zależnych od sekretu.
8. **SHA-256 instrukcjami procesora** (`k1_sha256.c`), gdy je ma: tym skrótem VMM sprawdza każdy blok aplikacji ze Sklepu.
9. **Sesja oddaje miejsce** (zamyka lukę z R87): dysk sesji przyjmuje `VIRTIO_BLK_T_DISCARD`, a VMM usuwa w skarbcu całe
   kawałki. Strefa zgłasza wolne miejsce sama, 90 s po starcie i co godzinę (`FITRIM`). Kawałka, którego nie ma, skarbiec
   nigdy nie zmyśla: VMM czyta go z pustego dysku, jak przed pierwszym zapisem — także starsza wersja K1.

### Procesor i jądro
10. **Pierwszeństwo procesora** (`k1_klatka`, `pierwszenstwo` i `odcinek_us`): wejście, ekran, pulpit, dźwięk, dekoder filmów
    i pośrednik grafiki mają nice −10 i odcinek 1 ms, wątki urządzeń VMM-a nice −4, a procesory strefy i programy — zwykłe 0.
    To nadal zwykła klasa planisty: żadna usługa nie może zabrać procesora na stałe. Pierwszeństwo ustawia nadzorca przed
    zrzuceniem uprawnień; usługa może je tylko oddać.
11. **Składanie obrazu w SSE2** (`k1_nakladanie.h`): te same wyniki co do bitu, cztery piksele naraz.
12. **Opcje jądra** (`jadro/k1.config`, `jadro/strefa.config`; na wyraźną zgodę właściciela także z list odrzuconych):
    `PREEMPT`, `JUMP_LABEL`, `LRU_GEN`, `SQUASHFS_FILE_DIRECT` z dekompresją na każdym procesorze, `X86_X2APIC` i `IRQ_REMAP`, `BQL`,
    `CRC_OPTIMIZATIONS`, `MQ_IOSCHED_DEADLINE`, `X86_UMIP`, `X86_MCE`; każda z powodem w komentarzu.

## Rozważone
- **Pierścień próśb w pamięci wspólnej zamiast komunikatów** (dotąd w „Później”) — odłożone: po wprowadzeniu potoku koszt
  jednego komunikatu to mała część drogi, a pierścień przeniósłby sprawdzanie na pamięć, którą druga strona zmienia w trakcie.
- **Klasa czasu rzeczywistego dla dźwięku** — odrzucone: usługa w pętli zabrałaby procesor całemu systemowi.
- **virtio-pci z MSI-X zamiast virtio-mmio** — odrzucone: magistrala PCI w VMM-ie to dużo nowego kodu na granicy zaufania,
  a cień rejestrów usuwa ten sam koszt.
- **Szyfrowanie instrukcjami AES** — odrzucone: zmiana szyfru to nowy format skarbca (ADR 0090, Z1).
- **`discard` przy montowaniu dysku sesji** — odrzucone: zgłasza każdy mały kawałek od razu; `FITRIM` raz na godzinę daje to samo
  bez pracy w trakcie używania.
