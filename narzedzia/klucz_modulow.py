"""K1 — the kernel module signing key (0.33.0, ADR 0134). Runs on the build host:
    python3 -I narzedzia/klucz_modulow.py KATALOG

Derives an RSA-2048 key and a self-signed X.509 certificate deterministically from the release seed
(environment K1_KLUCZ_PODPISU, 32 bytes in base64 — the same secret as manifests and Secure Boot, with its own
domain label "K1-MOD-RSA-v1"). Without the seed the key comes from a fixed, PUBLIC developer seed.

Writes to KATALOG:
  k1-mod.key (PEM, 0600 — scripts/sign-file reads it, then the build deletes it immediately)
  k1-mod.crt (PEM — embedded into the kernel via CONFIG_SYSTEM_TRUSTED_KEYS)

Same deterministic DER assembly as narzedzia/klucz_sb.py: RSASSA-PKCS1-v1_5 / SHA-512, fixed validity
(2026-01-01 .. 9999-12-31, serial 1) — identical inputs always yield identical bytes."""
import base64
import hashlib
import math
import os
import sys

E = 65537
DEV_SEED = hashlib.sha256("Kons K1: klucz deweloperski modulow jadra (publiczny, nie ufac)".encode()).digest()


class Strumien:
    """Deterministic bytes: SHAKE-256(label || seed || counter)."""

    def __init__(self, seed):
        self.seed, self.n = seed, 0

    def bajty(self, ile):
        self.n += 1
        return hashlib.shake_256(b"K1-MOD-RSA-v1" + self.seed + self.n.to_bytes(8, "big")).digest(ile)


MALE = [p for p in range(3, 2000) if all(p % d for d in range(2, int(p ** 0.5) + 1))]


def pierwsza(s, bity):
    while True:
        c = int.from_bytes(s.bajty(bity // 8), "big") | (3 << (bity - 2)) | 1
        if any(c % p == 0 for p in MALE) or (c - 1) % E == 0:
            continue
        d, r = c - 1, 0
        while d % 2 == 0:
            d //= 2
            r += 1
        ok = True
        for _ in range(64):
            a = 2 + int.from_bytes(s.bajty(bity // 8), "big") % (c - 3)
            x = pow(a, d, c)
            if x in (1, c - 1):
                continue
            for _ in range(r - 1):
                x = pow(x, 2, c)
                if x == c - 1:
                    break
            else:
                ok = False
                break
        if ok:
            return c


def dlugosc(n):
    if n < 128:
        return bytes([n])
    b = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return bytes([0x80 | len(b)]) + b


def tlv(tag, tresc):
    return bytes([tag]) + dlugosc(len(tresc)) + tresc


def liczba(v):
    b = v.to_bytes(max(1, (v.bit_length() + 8) // 8), "big")
    return tlv(0x02, b)


def oid(tekst):
    cz = [int(x) for x in tekst.split(".")]
    out = bytes([40 * cz[0] + cz[1]])
    for v in cz[2:]:
        k = [v & 0x7F]
        v >>= 7
        while v:
            k.append(0x80 | (v & 0x7F))
            v >>= 7
        out += bytes(reversed(k))
    return tlv(0x06, out)


def sekw(*cz):
    return tlv(0x30, b"".join(cz))


def nazwa(cn):
    return sekw(tlv(0x31, sekw(oid("2.5.4.10"), tlv(0x0C, "Kons K1".encode()))),
                tlv(0x31, sekw(oid("2.5.4.3"), tlv(0x0C, cn.encode()))))


def main():
    if len(sys.argv) != 2:
        sys.exit("użycie: klucz_modulow.py KATALOG")
    katalog = sys.argv[1]
    tekst = os.environ.get("K1_KLUCZ_PODPISU", "").strip()
    prawdziwy = bool(tekst)
    if prawdziwy:
        seed = base64.b64decode(tekst.replace("-", "+").replace("_", "/") + "=" * (-len(tekst) % 4))
        if len(seed) != 32:
            sys.exit("klucz_modulow: K1_KLUCZ_PODPISU musi mieć 32 bajty")
    else:
        seed = DEV_SEED
    s = Strumien(seed)
    while True:
        p, q = pierwsza(s, 1024), pierwsza(s, 1024)
        n = p * q
        if p != q and n.bit_length() == 2048:
            break
    if p < q:
        p, q = q, p
    lam = (p - 1) * (q - 1) // math.gcd(p - 1, q - 1)
    d = pow(E, -1, lam)
    klucz_der = sekw(liczba(0), liczba(n), liczba(E), liczba(d), liczba(p), liczba(q), liczba(d % (p - 1)), liczba(d % (q - 1)),
                     liczba(pow(q, -1, p)))

    rsa_pub = sekw(liczba(n), liczba(E))
    alg_rsa = sekw(oid("1.2.840.113549.1.1.1"), b"\x05\x00")
    spki = sekw(alg_rsa, tlv(0x03, b"\x00" + rsa_pub))
    # sha512WithRSAEncryption (1.2.840.113549.1.1.13) + SHA-512 DigestInfo (2.16.840.1.101.3.4.2.3)
    alg_podpisu = sekw(oid("1.2.840.113549.1.1.13"), b"\x05\x00")
    cn = "Kons K1 Kernel Modules" if prawdziwy else "Kons K1 moduly klucz deweloperski - NIE UFAC"
    kid = hashlib.sha1(rsa_pub).digest()
    rozszerzenia = sekw(
        sekw(oid("2.5.29.19"), tlv(0x01, b"\xff"), tlv(0x04, sekw())),                 # basicConstraints CA:FALSE
        sekw(oid("2.5.29.15"), tlv(0x01, b"\xff"), tlv(0x04, tlv(0x03, b"\x07\x80"))),  # keyUsage digitalSignature
        sekw(oid("2.5.29.37"), tlv(0x04, sekw(oid("1.3.6.1.5.5.7.3.3")))),              # extKeyUsage codeSigning
        sekw(oid("2.5.29.14"), tlv(0x04, tlv(0x04, kid))),                              # subjectKeyIdentifier
        sekw(oid("2.5.29.35"), tlv(0x04, sekw(tlv(0x80, kid)))),                        # authorityKeyIdentifier
    )
    tbs = sekw(tlv(0xA0, liczba(2)), liczba(1), alg_podpisu, nazwa(cn),
               sekw(tlv(0x17, b"260101000000Z"), tlv(0x18, b"99991231235959Z")), nazwa(cn), spki,
               tlv(0xA3, rozszerzenia))
    digest_info = sekw(sekw(oid("2.16.840.1.101.3.4.2.3"), b"\x05\x00"), tlv(0x04, hashlib.sha512(tbs).digest()))
    em = b"\x00\x01" + b"\xff" * (256 - 3 - len(digest_info)) + b"\x00" + digest_info
    podpis = pow(int.from_bytes(em, "big"), d, n).to_bytes(256, "big")
    cert = sekw(tbs, alg_podpisu, tlv(0x03, b"\x00" + podpis))

    def pem(rodzaj, der):
        b = base64.b64encode(der).decode()
        return f"-----BEGIN {rodzaj}-----\n" + "\n".join(b[i:i + 64] for i in range(0, len(b), 64)) + \
            f"\n-----END {rodzaj}-----\n"

    os.makedirs(katalog, exist_ok=True)
    sciezka = os.path.join(katalog, "k1-mod.key")
    fd = os.open(sciezka, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        f.write(pem("RSA PRIVATE KEY", klucz_der))
    with open(os.path.join(katalog, "k1-mod.crt"), "w") as f:
        f.write(pem("CERTIFICATE", cert))
    print(f"klucz_modulow: {'klucz wydania' if prawdziwy else 'klucz deweloperski (publiczny)'}, "
          f"certyfikat {hashlib.sha256(cert).hexdigest()[:16]}")


main()
