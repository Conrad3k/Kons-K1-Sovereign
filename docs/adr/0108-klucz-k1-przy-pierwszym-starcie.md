# 0108. Klucz K1 przy pierwszym starcie z Secure Boot

- Status: Przyjęty; wdrożony w 0.29.0
- Data: 2026-12-23
- Dotyczy: ADR 0021 i 0022 (Secure Boot, klucz K1 w MOK, miejsca A/B), ADR 0058 (menu GRUB-a), ADR 0100 (dwa języki)

## Kontekst
K1 jest podpisany własnym kluczem, a komputer z włączonym Secure Boot zna tylko klucze Microsoftu. Shim i GRUB
(podpisane przez Microsoft i Canonical) startowały, ale `k1.efi` już nie: użytkownik widział dwa wiersze „nie może
wystartować” i musiał sam wiedzieć, że trzeba wejść w MokManagera i dopisać klucz. Kto włożył pendrive z K1 do nowego
komputera, najczęściej na tym kończył. Właściciel poprosił, żeby K1 sam prowadził przez ten krok: najpierw ekran
z wyjaśnieniem, co się zaraz pokaże i co wybrać, potem MokManager.

## Decyzja
1. **GRUB sprawdza klucz, zanim uruchomi system.** Obok K1 leży `k1/klucz.efi` — najmniejszy program EFI, podpisany tym
   samym kluczem, co `k1.efi`. Gdy Secure Boot jest włączony, GRUB próbuje go załadować: nie da się — komputer nie zna klucza
   K1. Próba niczego nie uruchamia i trwa ułamek sekundy; przy wyłączonym Secure Boot w ogóle jej nie ma.
2. **Bez klucza pokazuje się karta K1**, nie błąd: „Jeszcze jeden krok: klucz K1”, cztery kroki w MokManagerze słowami, które
   użytkownik za chwilę zobaczy (MokManager jest tylko po angielsku), i Enter. Karta jest w stylu K1, po polsku albo po angielsku
   (klawisz L przełącza język), a rysuje ją GRUB z gotowego obrazu (`narzedzia/ekran_klucza.c`) — w trybie Secure Boot GRUB nie
   czyta niczego więcej.
3. **Klucz jest pierwszym plikiem** głównego katalogu partycji startowej (`K1.cer`), więc w MokManagerze stoi na górze listy.
   „Enroll key from disk” nie wymaga hasła, jest tylko obecność człowieka przy klawiaturze — to zasada shima i jej nie obchodzimy:
   K1 **nie dopisuje klucza sam** i nie wyłącza Secure Boot.
4. **Po wyjściu z MokManagera bez klucza karta wraca.** Komputer nie zostaje na czarnym ekranie; z karty
   można też wejść w ustawienia firmware'u (B) i wyłączyć komputer (W). Menu z trybem ratunkowym tu nie pomoże: bez klucza nie
   uruchomi się żadna wersja K1.
5. **Tak samo wszędzie:** pendrive, płyta i dysk po instalacji mają te same pliki (`pliki_klucza`, `scripts/wspolne.sh`).
   Instalator jak dotąd przygotowuje klucz przed pierwszym startem z dysku; karta jest drugą siatką.
6. **Klucz deweloperski nie jest proponowany.** Karta powstaje tylko w budowie z kluczem wydania i w obrazach testowych; budowa
   bez klucza mówi jak dotąd, że nie ma podpisu.

## Czego nie robimy
- Podpis Microsoftu dla własnego shima (wymaga firmy, audytu i czekania) — wracamy do tematu przy 1.0.
- Zapisanie prośby o klucz ze środka K1 (`MokNew`) na pendrivie: bez startu systemu nie ma kto jej zapisać.

## Konsekwencje
- Komputer z wyłączonym „Microsoft 3rd Party UEFI CA” (część ThinkPadów i laptopów „Secured-core”) nie uruchomi już shima
  i karty nie zobaczy — trzeba włączyć tę opcję w firmware; mówi o tym `docs/INSTRUKCJA.md`.
- Drzwi w jedną stronę: brak. Starsza wersja K1 tych plików nie używa i ich nie rusza.
