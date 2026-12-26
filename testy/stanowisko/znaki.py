# K1 — the host stand's scenario for 0.31.0 (ADR 0123): characters of other scripts and emoji in a zone's program. Run with
#   scripts/stanowisko.sh testy/stanowisko/znaki.py
# A page draws one character of each script on a canvas and compares it with a character that no font has (its frame with
# the number); an emoji must have colours too. The result comes in the page's title. A picture for a look: znaki.ppm.
# Run inside stanowisko.py (its functions).
PROBY = {"ja": "あ", "zh": "测", "tw": "體", "ko": "한", "ru": "Ж", "el": "Ω", "emoji": "😀", "flaga": "🇵🇱"}
with open(f"{ROOT}/tmp/znaki.html", "w") as f:
    f.write("<!doctype html><html><head><meta charset=utf-8><style>@keyframes a{to{margin-left:300px}}"
            "#a{width:20px;height:6px;background:red;animation:a 1s infinite}p{font-size:28px}</style></head><body><div id=a></div>"
            "<p lang=ja>日本語のテスト、ひらがな カタカナ<p lang=zh-CN>中文测试 简体字<p lang=zh-TW>繁體中文測試<p lang=ko>한국어 시험"
            "<p>Привет Ελληνικά zażółć gęślą jaźń<p>😀🎉🚀🍓 🇵🇱 ❤️<script>"
            "const rys = z => { const c = document.createElement('canvas'); c.width = c.height = 48; const g = c.getContext('2d');"
            "g.font = '32px sans-serif'; g.fillText(z, 2, 38); return g.getImageData(0, 0, 48, 48).data; };"
            "const brak = rys('\\u{10FFFD}').join(), barwy = d => { let n = 0; for (let i = 0; i < d.length; i += 4)"
            "n += d[i + 3] > 200 && Math.max(d[i], d[i + 1], d[i + 2]) - Math.min(d[i], d[i + 1], d[i + 2]) > 60; return n; };"
            f"const p = {PROBY!r}; let w = 'znaki:'; for (const k in p) {{ const d = rys(p[k]); w += ' ' + k + '=' +"
            "(d.join() === brak || !d.some(x => x) ? 'brak' : barwy(d) > 40 ? 'barwny' : 'jest'); }"
            "document.title = w + ' koniec';</script></body></html>")


def wynik():
    log_f.flush()
    return re.findall(r'set_title\("znaki: ([^"]*) koniec', open(f"{praca}/firefox.log", errors="replace").read())


klawisz(KLAWISZE["l"], ctrl=True)
pisz("file:///tmp/znaki.html\n")
for _ in range(200):
    if wynik():
        break
    time.sleep(0.1)
time.sleep(2)
jest = dict(x.split("=") for x in (wynik() or [""])[-1].split())
for k in PROBY:
    dobrze = "barwny" if k in ("emoji", "flaga") else "jest"
    sprawdz(f"znak „{PROBY[k]}” ({k}): {jest.get(k, 'strona nic nie powiedziała')}", jest.get(k) == dobrze)
zrzut("znaki")
