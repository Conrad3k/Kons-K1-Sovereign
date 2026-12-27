# K1 — the host stand's scenario for #179 (0.32.0): a live broadcast, as YouTube sends it — through MediaSource, in pieces
# that come one after another, without an end (duration = Infinity), with H.264 and with AAC: broadcasts have no Opus,
# which ordinary films there have. Firefox's own decoders have no AAC on Linux; it comes from our FFmpeg in the zone
# image, and until 0.32.0 that had H.264 only — a broadcast did not start at all.
# The film is made on this computer (ffmpeg from the host's packages — only here, not in the image). The page says in its
# title what the browser can play, how many frames and seconds it played, and the loudest sample of the decoded sound
# (OfflineAudioContext: no sound card needed); the sound is a sine of 440 Hz, so an empty decoder would show 0. What the
# browser can play is asked each time: before its decoders' process has started, Firefox says yes to everything.
#   scripts/stanowisko.sh testy/stanowisko/na_zywo.py
# Run inside stanowisko.py (its functions).
import base64
import shutil

FFMPEG = shutil.which("ffmpeg")
KAWALKI = "+frag_keyframe+empty_moov+default_base_moof"
sprawdz("ffmpeg na komputerze (transmisja próbna)", FFMPEG is not None)
subprocess.run([FFMPEG, "-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc2=size=640x360:rate=30", "-t", "12",
                "-c:v", "libx264", "-profile:v", "high", "-pix_fmt", "yuv420p", "-g", "30", "-movflags", KAWALKI,
                f"{ROOT}/tmp/zywo-v.mp4"], check=True)
subprocess.run([FFMPEG, "-loglevel", "error", "-y", "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=48000", "-t", "12",
                "-af", "volume=4", "-c:a", "aac", "-b:a", "128k", "-movflags", KAWALKI, "-frag_duration", "1000000",
                f"{ROOT}/tmp/zywo-a.mp4"], check=True)
DANE = {n: base64.b64encode(open(f"{ROOT}/tmp/zywo-{n}.mp4", "rb").read()).decode() for n in "va"}
STRONA = """<!doctype html><meta charset=utf-8><title>zywo=czeka</title><body style='margin:0'>
<video id=v muted width=640 height=360></video><script>
const V = 'video/mp4; codecs="avc1.64001E"', A = 'audio/mp4; codecs="mp4a.40.2"', HE = 'audio/mp4; codecs="mp4a.40.5"';
const dane = s => Uint8Array.from(atob(s), z => z.charCodeAt(0)), v = document.getElementById('v');
const umie = () => 'aac=' + MediaSource.isTypeSupported(A) + ' he=' + MediaSource.isTypeSupported(HE) + ' h264=' + MediaSource.isTypeSupported(V);
let blad = '', szczyt = -1;
function kawalki(b) { // the header (ftyp + moov), then one piece for each moof + mdat
    const w = [], d = new DataView(b.buffer);
    let od = 0;
    for (let i = 0; i < b.length;) {
        const n = d.getUint32(i), t = String.fromCharCode(...b.slice(i + 4, i + 8));
        if (t === 'moof' || t === 'mfra') { w.push(b.slice(od, i)); od = i; }
        if (t === 'mfra') break;
        i += n;
    }
    return w;
}
const wideo = dane('@V@'), dzwiek = dane('@A@');
new OfflineAudioContext(1, 48000, 48000).decodeAudioData(dzwiek.slice().buffer).then(
    b => { szczyt = Math.round(100 * b.getChannelData(0).reduce((m, x) => Math.max(m, Math.abs(x)), 0)); }, () => { szczyt = -2; });
const ms = new MediaSource();
v.src = URL.createObjectURL(ms);
v.onerror = () => { blad = ' blad=' + v.error.code; };
ms.onsourceopen = () => {
    ms.duration = Infinity;
    for (const [typ, b] of [[V, wideo], [A, dzwiek]]) {
        let s;
        try { s = ms.addSourceBuffer(typ); } catch (e) { blad = ' blad=' + e.name; continue; }
        const k = kawalki(b);
        const dalej = () => { if (k.length && !s.updating && ms.readyState === 'open') s.appendBuffer(k.shift()); };
        dalej();
        setInterval(dalej, 400); // a second of the broadcast each 0.4 s
    }
};
v.play().catch(() => {});
setInterval(() => { const q = v.getVideoPlaybackQuality();
    document.title = 'zywo=' + (v.currentTime > 0 ? 'gra' : 'stoi') + ' ' + umie() + ' klatki=' + q.totalVideoFrames + ' sekund=' +
        Math.floor(v.currentTime) + ' dzwiek=' + v.mozHasAudio + ' szczyt=' + szczyt + blad; }, 500);
</script></body>"""
with open(f"{ROOT}/tmp/zywo.html", "w") as f:
    f.write(STRONA.replace("@V@", DANE["v"]).replace("@A@", DANE["a"]))


def tytul_transmisji():
    log_f.flush()
    t = re.findall(r'set_title\("(zywo=[^"]*)', open(f"{praca}/firefox.log", errors="replace").read())
    return t[-1] if t else ""


def liczba(nazwa):
    m = re.search(nazwa + r"=(-?\d+)", tytul_transmisji())
    return int(m.group(1)) if m else -1


klawisz(KLAWISZE["l"], ctrl=True)
time.sleep(0.5)
pisz("file:///tmp/zywo.html\n")
for _ in range(50):  # up to 25 s: the decoders' processes start
    time.sleep(0.5)
    if liczba("sekund") >= 6 or "blad=" in tytul_transmisji():
        break
t = tytul_transmisji()
print(f"  tytuł strony: {t}", flush=True)
sprawdz("Firefox umie AAC (MediaSource: mp4a.40.2 i mp4a.40.5)", "aac=true he=true" in t)
sprawdz("transmisja bez końca gra (co najmniej 6 s, 60 klatek, bez błędu)", liczba("sekund") >= 6 and liczba("klatki") >= 60 and "blad=" not in t)
sprawdz("jej dźwięk jest rozpakowany (nie cisza)", "dzwiek=true" in t and liczba("szczyt") >= 20)
zrzut("na-zywo")
