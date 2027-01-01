# 0136. Pełny obraz ISO: instalacja, sterowniki i Przeglądarka z płyty

- Status: Przyjęty; wdrożony w 0.33.6 (Beta)
- Data: 2027-01-01
- Dotyczy: ADR 0010 (start z ISO — zmienia zawartość), ADR 0050 (obraz przeglądarki), ADR 0122 (zwiadowca), ADR 0134 (obraz
  sterowników); RYZYKA R97; zgłoszenie #205

## Kontekst
ISO miało tylko jądro z rdzeniem (ok. 40 MB). W maszynie wirtualnej K1 z niego startował, ale nie dało się go zainstalować,
Przeglądarka nie działała, a sterowniki ładowane od 0.33.0 z osobnego obrazu były niedostępne. Użytkownik (#205) musiał zamieniać
obraz USB na dysk wirtualny — krok, na którym większość osób kończy próbę. K1 nie ma sterownika systemu plików płyt (ISO 9660) i nie
chcemy go: to kod jądra, który czyta niezaufany nośnik.

## Decyzja
1. **ISO niesie tę samą partycję K1-EFI, co obraz USB**, bez pustych miejsc: miejsce A jako `/k1/a.img` (z niego GRUB uruchamia K1),
   reszta jako `/k1/reszta.img`. Budowa składa partycję z gotowego ISO z powrotem i porównuje z obrazem USB (`scripts/plyta.py`).
2. **Blok „K1P1”** w obszarze systemowym ISO (bajt 28672) mówi, gdzie leżą te części. Ma 512 bajtów, stały układ i skrót przeciw
   uszkodzeniom (`k1_plyta.h`; test i fuzzing).
3. **Jądro nie czyta systemu plików płyty.** Blok czyta zwiadowca w swojej klatce (ADR 0122), nadzorca sprawdza go pole po polu i składa
   z części jedno urządzenie tylko do odczytu (device-mapper: `linear` i `zero`). Od tej chwili K1 widzi zwykłą partycję K1-EFI:
   Instalator, obraz sterowników i obrazy stref działają bez zmian, każde ze swoim sprawdzeniem (podpis, skróty, dm-verity).
4. Tak samo działa płyta, napęd wirtualny i **ISO nagrane na pendrive**. Napęd jest najpierw pytany, czy leży w nim płyta.
5. W jądrze: napęd optyczny (`BLK_DEV_SR`) i `DM_ZERO`.

## Konsekwencje
- ISO rośnie z ok. 40 do ok. 280–350 MB. Osobnego małego ISO nie ma: dwa obrazy do wyboru to gorszy problem niż jeden większy.
- Z płyty nie ma zapisu: dane znikają po wyłączeniu, dopóki K1 nie zostanie zainstalowany na dysku.
- Blok nie jest zaufaniem: podmieniony wskaże najwyżej inne bajty, a te nie przejdą podpisu ani dm-verity.
- Drzwi w jedną stronę: brak.
