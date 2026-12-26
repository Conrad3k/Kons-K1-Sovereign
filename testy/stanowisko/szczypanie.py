# K1 — the host stand's scenario for 0.30.0 (ADR 0115): two fingers pinch over the page, as the VMM says it (EV_MSC /
# MSC_GESTURE: the phase above, the scale in thousandths below; src/strefa/wejscie.c). The real Firefox gets
# zwp_pointer_gesture_pinch_v1 from our compositor and enlarges the page — visualViewport.scale, which the page itself
# puts into its title. Then back, a pinch broken off, and the two fingers scroll as before. Run inside stanowisko.py.
EV_MSC, MSC_GESTURE = 4, 2
with open(f"{ROOT}/tmp/s.html", "w") as f:
    f.write("<!doctype html><html><head><meta charset=utf-8><title>s=100</title></head><body style='margin:0'><script>"
            "for (let i = 0; i < 60; i++) { const d = document.createElement('div'); d.style.height = '200px';"
            " d.style.background = 'hsl(' + (i * 37 % 360) + ',70%,50%)'; d.textContent = 'blok ' + i;"
            " document.body.appendChild(d); }"
            "const v = visualViewport, t = () => { document.title = 's=' + Math.round(v.scale * 100) + ' y=' +"
            " Math.round(scrollY + v.offsetTop); };"
            "v.addEventListener('resize', t); v.addEventListener('scroll', t); addEventListener('scroll', t);</script></body></html>")


def szczyp(*skale, koniec=True):  # a pinch: begin, the scales one after another, end
    for faza, s in [(1, 1000)] + [(2, s) for s in skale] + ([(3, 1000)] if koniec else []):
        ev(EV_MSC, MSC_GESTURE, faza << 16 | s)
        syn()
        time.sleep(0.03)


def stan():  # the last (scale in per cent, position) the page said
    log_f.flush()
    t = re.findall(r'set_title\("s=(\d+) y=(\d+)', open(f"{praca}/firefox.log", errors="replace").read())
    return (int(t[-1][0]), int(t[-1][1])) if t else (100, 0)


def zdarzen(co):  # events of that kind Firefox got from its pinch object
    log_f.flush()
    return len(re.findall(rf"zwp_pointer_gesture_pinch_v1[@#]\d+\.{co}\(", open(f"{praca}/firefox.log", errors="replace").read()))


klawisz(KLAWISZE["t"], ctrl=True)
time.sleep(3)
pisz("file:///tmp/s.html\n")
time.sleep(5)
idz(*SRODEK)
time.sleep(0.5)
szczyp(*range(1050, 2050, 50))
time.sleep(2)
s1 = stan()[0]
sprawdz(f"palce rozsunięte: strona powiększona ({s1} %)", 150 <= s1 <= 250)
sprawdz("Firefox dostał początek, zmiany i koniec szczypania", zdarzen("begin") == 1 and zdarzen("update") >= 10 and zdarzen("end") == 1)
zrzut("powiekszona")
palce(40)
time.sleep(2)
s2, y2 = stan()
sprawdz(f"dwa palce przewijają powiększoną stronę ({s2} %, y={y2})", s2 == s1 and y2 > 0)
szczyp(*range(950, 250, -50))
time.sleep(2)
sprawdz("palce zsunięte: strona w zwykłej wielkości", stan()[0] == 100)
szczyp(1200, 1400, koniec=False)
klik(*SRODEK)  # the fingers went away without a word (the window lost the pointer): the next pinch starts anew
szczyp(*range(1050, 1550, 50))
time.sleep(2)
sprawdz("szczypanie urwane, potem nowe: strona powiększona, każdy początek ma koniec", stan()[0] > 100 and
        zdarzen("begin") == zdarzen("end") == 4)
