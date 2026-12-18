# K1 — the host stand's scenario for 0.24.0 (#67, the owner: "the browser closes when I resize its window while a film
# plays"): film.py starts a looping H.264 film, then the display of the session changes size many times in a row (the
# list from scripts/stanowisko.sh, as for rozmiar.py, but faster and starting once the film plays). Before the fix the
# compositor drew damage gathered at the old, larger size past the new buffer (scena.c) — ASan here, a dead compositor
# and browser on the laptop. Firefox and the compositor must survive every change.
#   scripts/stanowisko.sh testy/stanowisko/film_rozmiar.py
# Run inside stanowisko.py (its functions).
TU = os.path.dirname(os.path.abspath(scenariusz))
exec(open(f"{TU}/film.py").read())
exec(open(f"{TU}/rozmiar.py").read().split('sprawdz("lista zmian')[0])  # its list and helpers, not its steps
sprawdz("lista zmian rozmiaru (K1_EKRAN_POTEM) jest", len(lista) >= 10)
ile_zmian = lambda: len(re.findall(r"stanowisko: ekran \d+x\d+ \(zmiana", log_kompozytora()))
t0 = time.time()
while ile_zmian() < len(lista) and time.time() - t0 < koniec_ms / 1000 + 60 and ff.poll() is None:
    idz(200 + int(time.time() * 97) % 400, 200 + int(time.time() * 53) % 200)
    time.sleep(0.2)
time.sleep(8)
print(f"  zmiany: {ile_zmian()} z {len(lista)}; tytuł: {tytul_filmu()}", flush=True)
sprawdz(f"Firefox żyje po zmianach rozmiaru z filmem (kod wyjścia: {ff.poll()})", ff.poll() is None)
m = re.search(r"klatki=(\d+)", tytul_filmu())
sprawdz("film grał dalej (ponad 1000 klatek)", m is not None and int(m.group(1)) > 1000)
zrzut("film-rozmiar-koniec")
