"""Writes test/vectors.h: answers from other programs, for test_chat.cpp to check our own code against.
Needs Python with the "cryptography" package:  python make_vectors.py"""
import hashlib, pathlib, random
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

rnd = random.Random(8439)
c = lambda b: "{" + ",".join(str(x) for x in b) + "}" if b else "{0}"
out = ["// Made by make_vectors.py. Do not edit.", "struct Hash { const char *text; unsigned char want[32]; };", "static const Hash HASHES[] = {"]
for n in (0, 1, 3, 55, 56, 57, 63, 64, 65, 119, 120, 127, 128, 200):
    text = "".join(rnd.choice("abcdefghijklmnopqrstuvwxyz0123456789 ") for _ in range(n))
    out.append(f'  {{"{text}", {c(hashlib.sha256(text.encode()).digest())}}},')
out += ["};", "struct Word { const char *word; unsigned char key[32]; };", "static const Word WORDS[] = {"]
for word in ("change this word", "a", "নদীর ধারে বাড়ি", "the lane behind the mosque 2026"):
    data = word.encode()[:60]
    key = hashlib.sha256(b"Far Chat group key 1" + data).digest()
    for _ in range(20000):
        key = hashlib.sha256(key + data).digest()
    escaped = "".join("\\x%02x" % b for b in word.encode())
    out.append(f'  {{"{escaped}", {c(key)}}},')
out += ["};", "struct Locked { unsigned char key[32], nonce[12]; int aadLen; unsigned char aad[40]; int n; unsigned char plain[260], sealed[276]; };", "static const Locked LOCKED[] = {"]
for n in list(range(0, 70)) + [127, 128, 129, 191, 192, 193, 217, 255, 256]:
    key, nonce = rnd.randbytes(32), rnd.randbytes(12)
    aad = rnd.randbytes(rnd.choice((0, 1, 15, 16, 17, 33)))
    plain = rnd.randbytes(n)
    sealed = ChaCha20Poly1305(key).encrypt(nonce, plain, aad)
    out.append(f"  {{{c(key)}, {c(nonce)}, {len(aad)}, {c(aad)}, {n}, {c(plain)}, {c(sealed)}}},")
out.append("};")
pathlib.Path(__file__).with_name("vectors.h").write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")
print("vectors.h written")
