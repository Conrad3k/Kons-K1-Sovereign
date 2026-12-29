"""K1 — builds the binary module index `indeks.bin` (format K1M1) for sterowniki.img (0.33.0, ADR 0134).

Reads every signed `.ko` under KATALOG_MODULOW (relative paths `moduly/...ko`), extracts ELF `.modinfo`
(depends, softdep, alias) deterministically, adds K1's explicit softdeps for drivers that call request_module()
without MODULE_SOFTDEP (iwlwifi op_modes, HDA codecs before snd_hda_intel, USB Ethernet PHYs, dell_smbios_wmi),
and writes a flat, aligned little-endian binary table validated at runtime by src/wspolne/k1_moduly.c.

Usage:
    python3 -I narzedzia/indeks_modulow.py KATALOG_STEROWNIKOW WYJSCIE [--wyklucz nazwa1,nazwa2]"""
import fnmatch
import os
import struct
import sys

# Explicit softdeps for drivers that call request_module() without MODULE_SOFTDEP in Linux 7.3 (K1 has no modprobe).
# Key: normalized module name (underscores). Value: (pre_list, post_list) of module names or prefixes ending with '*'.
DODATKOWE_SOFTDEP = {
    "iwlwifi": ([], ["iwldvm", "iwlmvm", "iwlmld"]),
    "snd_hda_intel": (["snd_hda_codec_*"], []),
    "lan78xx": (["microchip"], []),
    "asix": (["ax88796b"], []),
    "smsc95xx": (["smsc"], []),
    "dell_laptop": (["dell_smbios_wmi"], []),
    "dell_pc": (["dell_smbios_wmi"], []),
}


def norm(nazwa):
    return nazwa.replace("-", "_")


def czytaj_modinfo(sciezka):
    """Extract NUL-separated key=value entries from the ELF64 .modinfo section of a .ko file."""
    dane = open(sciezka, "rb").read()
    if len(dane) < 64 or dane[:4] != b"\x7fELF" or dane[4] != 2 or dane[5] != 1:
        raise ValueError(f"{sciezka}: not a 64-bit little-endian ELF")
    e_shoff, = struct.unpack_from("<Q", dane, 40)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", dane, 58)
    if e_shstrndx >= e_shnum or e_shoff + e_shentsize * e_shnum > len(dane):
        raise ValueError(f"{sciezka}: invalid ELF section header table")

    def sekcja(i):
        off = e_shoff + i * e_shentsize
        sh_name, _type, _flags, _addr, sh_off, sh_size = struct.unpack_from("<IIQQQQ", dane, off)
        return sh_name, sh_off, sh_size

    _, str_off, str_size = sekcja(e_shstrndx)
    strtab = dane[str_off:str_off + str_size]
    for i in range(e_shnum):
        sh_name, sh_off, sh_size = sekcja(i)
        end = strtab.find(b"\x00", sh_name)
        if end >= 0 and strtab[sh_name:end] == b".modinfo":
            raw = dane[sh_off:sh_off + sh_size]
            prefiksy = (b"depends=", b"alias=", b"softdep=")
            return [x.decode("ascii", "strict") for x in raw.split(b"\x00") if x.startswith(prefiksy)]
    return []


def parsuj_softdep(wartosc):
    """Parse 'pre: a b post: c d' into (pre_tokens, post_tokens)."""
    pre, post, tryb = [], [], None
    for tok in wartosc.split():
        if tok == "pre:":
            tryb = pre
        elif tok == "post:":
            tryb = post
        elif tryb is not None:
            tryb.append(tok)
    return pre, post


def main():
    wyklucz = set()
    args = sys.argv[1:]
    if len(args) >= 2 and args[-2] == "--wyklucz":
        wyklucz = {norm(x.strip()) for x in args[-1].split(",") if x.strip()}
        args = args[:-2]
    if len(args) != 2:
        sys.exit("użycie: indeks_modulow.py KATALOG_STEROWNIKOW WYJSCIE [--wyklucz a,b]")
    kat, wyjscie = args
    kat_mod = os.path.join(kat, "moduly")

    pliki = []
    for root, dirs, files in os.walk(kat_mod):
        dirs.sort()
        for f in sorted(files):
            if f.endswith(".ko"):
                rel = os.path.relpath(os.path.join(root, f), kat).replace(os.sep, "/")
                nazwa = norm(f[:-3])
                if nazwa in wyklucz:
                    continue
                pliki.append((nazwa, rel, os.path.join(root, f)))
    pliki.sort(key=lambda x: x[0])

    # Check uniqueness
    po_nazwie = {}
    moduly = []
    for nazwa, rel, pelna in pliki:
        if nazwa in po_nazwie:
            sys.exit(f"indeks_modulow: powtórzona nazwa modułu {nazwa}")
        wpisy = czytaj_modinfo(pelna)
        deps, aliases, pre_tok, post_tok = [], [], [], []
        for w in wpisy:
            if w.startswith("depends="):
                for d in w[8:].split(","):
                    if d.strip():
                        deps.append(norm(d.strip()))
            elif w.startswith("alias="):
                al = w[6:].strip()
                if al:
                    aliases.append(al)
            elif w.startswith("softdep="):
                pr, po = parsuj_softdep(w[8:])
                pre_tok.extend(pr)
                post_tok.extend(po)
        po_nazwie[nazwa] = len(moduly)
        moduly.append({
            "nazwa": nazwa,
            "sciezka": rel,
            "deps_nazwy": deps,
            "aliases": sorted(set(aliases)),
            "pre_tok": pre_tok,
            "post_tok": post_tok,
        })

    # Resolve softdep tokens (module names, wildcards like snd_hda_codec_*, or modalias strings like platform:idma64)
    def rozwiaz_tok(tok, sam):
        wynik = []
        if tok.endswith("*"):
            for m in moduly:
                if m["nazwa"] != sam and fnmatch.fnmatchcase(m["nazwa"], tok):
                    wynik.append(po_nazwie[m["nazwa"]])
            return wynik
        nt = norm(tok)
        if nt in po_nazwie:
            if nt != sam:
                wynik.append(po_nazwie[nt])
            return wynik
        if ":" in tok:
            for idx, m in enumerate(moduly):
                if m["nazwa"] == sam:
                    continue
                if any(fnmatch.fnmatchcase(tok, al) for al in m["aliases"]):
                    wynik.append(idx)
        return wynik

    zal = []
    rekordy = []
    for idx, m in enumerate(moduly):
        # Hard dependencies (must exist unless built-in)
        dep_idx = []
        for dn in m["deps_nazwy"]:
            if dn in po_nazwie and po_nazwie[dn] not in dep_idx:
                dep_idx.append(po_nazwie[dn])
        pre_toks = list(m["pre_tok"])
        post_toks = list(m["post_tok"])
        if m["nazwa"] in DODATKOWE_SOFTDEP:
            ep, eo = DODATKOWE_SOFTDEP[m["nazwa"]]
            pre_toks.extend(ep)
            post_toks.extend(eo)
        pre_idx = []
        for tok in pre_toks:
            for j in rozwiaz_tok(tok, m["nazwa"]):
                if j not in dep_idx and j not in pre_idx:
                    pre_idx.append(j)
        post_idx = []
        for tok in post_toks:
            for j in rozwiaz_tok(tok, m["nazwa"]):
                if j not in dep_idx and j not in pre_idx and j not in post_idx:
                    post_idx.append(j)
        dep_od = len(zal)
        zal.extend(dep_idx)
        zal.extend(pre_idx)
        zal.extend(post_idx)
        rekordy.append((m["nazwa"], m["sciezka"], dep_od, len(dep_idx), len(pre_idx), len(post_idx)))

    # Build deterministic string pool and modalias table
    teksty = bytearray()
    tekst_mapa = {}

    def dodaj_tekst(s):
        if s in tekst_mapa:
            return tekst_mapa[s]
        b = s.encode("ascii")
        if b"\x00" in b:
            sys.exit(f"indeks_modulow: NUL w napisie {s!r}")
        off = len(teksty)
        teksty.extend(b)
        teksty.append(0)
        tekst_mapa[s] = off
        return off

    wzorce = []
    for idx, m in enumerate(moduly):
        for al in m["aliases"]:
            wzorce.append((al, idx))
    # Sort patterns deterministically (by alias, then module index)
    wzorce.sort()

    wpisy_bin = bytearray()
    for nazwa, sciezka, dep_od, dep_ile, pre_ile, post_ile in rekordy:
        wpisy_bin.extend(struct.pack("<IIIHHHHI", dodaj_tekst(nazwa), dodaj_tekst(sciezka),
                                     dep_od, dep_ile, pre_ile, post_ile, 0, 0))
    zal_bin = b"".join(struct.pack("<I", z) for z in zal)
    wzorce_bin = bytearray()
    for al, idx in wzorce:
        wzorce_bin.extend(struct.pack("<II", dodaj_tekst(al), idx))

    if not teksty:
        teksty.append(0)
    naglowek = struct.pack("<4sIIIIIII", b"K1M1", 1, len(moduly), len(zal), len(wzorce), len(teksty), 0, 0)
    calosc = naglowek + wpisy_bin + zal_bin + wzorce_bin + teksty
    with open(wyjscie, "wb") as f:
        f.write(calosc)
    print(f"indeks_modulow: {len(moduly)} modułów, {len(zal)} zależności, {len(wzorce)} wzorców ({len(calosc)} B)")


main()
