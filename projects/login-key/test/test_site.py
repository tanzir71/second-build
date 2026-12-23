"""Plays the website for Login Key, with real signatures on the curve P-256.

    g++ -std=c++17 sim_key.cpp -o sim_key
    python test_site.py ./sim_key

sim_key runs the rules of the key (key_logic.h) on a computer. This file talks to it the way a browser
talks to a security key, and checks every answer the way a website does: the certificate, the signature
at registration, and the signature and the count at every login. It needs the Python package "cryptography".
The two steps of curve arithmetic, which mbedTLS does on the real board, are done here.
"""
import hashlib
import hmac
import os
import subprocess
import sys

from cryptography import x509
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils

checks = failed = 0


def check(what, fine):
    global checks, failed
    checks += 1
    if not fine:
        failed += 1
        print("FAILED:", what)


def public_of(priv):
    number = int.from_bytes(priv, "big")
    key = ec.derive_private_key(number, ec.SECP256R1())
    return key.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)


def sign(priv, digest, deterministic=False):
    key = ec.derive_private_key(int.from_bytes(priv, "big"), ec.SECP256R1())
    how = ec.ECDSA(utils.Prehashed(hashes.SHA256()), deterministic_signing=True) if deterministic else ec.ECDSA(utils.Prehashed(hashes.SHA256()))
    r, s = utils.decode_dss_signature(key.sign(digest, how))
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


def verifies(pub, signature, message):
    try:
        ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), pub).verify(signature, message, ec.ECDSA(hashes.SHA256()))
        return True
    except (InvalidSignature, ValueError):
        return False


def der_length(data):
    """How long the first DER value in data is, with its own header."""
    if data[1] < 0x80:
        return 2 + data[1]
    more = data[1] & 0x7F
    return 2 + more + int.from_bytes(data[2:2 + more], "big")


class Key:
    """The key at the other end of a USB cable."""

    def __init__(self, program, seed):
        self.p = subprocess.Popen([program, str(seed)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
        self.curve_steps = 0
        self.asking = self.wiped = False
        self.channel = None

    def command(self, line):
        self.p.stdin.write(line + "\n")
        self.p.stdin.flush()
        out = []
        while True:
            got = self.p.stdout.readline()
            if not got:
                raise RuntimeError("the key program stopped")
            got = got.strip()
            if got == ".":
                return out
            if got.startswith("K "):                                   # the key wants a public key worked out
                self.curve_steps += 1
                self.p.stdin.write(public_of(bytes.fromhex(got[2:])).hex() + "\n")
                self.p.stdin.flush()
            elif got.startswith("G "):                                 # the key wants a signature made
                self.curve_steps += 1
                priv, digest = got[2:].split()
                self.p.stdin.write(sign(bytes.fromhex(priv), bytes.fromhex(digest)).hex() + "\n")
                self.p.stdin.flush()
            elif got.startswith("L "):
                self.asking, self.wiped = got[2] == "1", got[4] == "1"
            elif got:
                out.append(got)

    def wait(self, ms, down=False):
        self.command("T %d %d" % (ms, 1 if down else 0))

    def press(self):
        self.wait(10, True)
        self.wait(60, True)
        self.wait(60, False)

    def exchange(self, channel, cmd, data):
        """One whole message there and one back, cut into USB messages of 64 bytes."""
        head = channel.to_bytes(4, "big")
        packets = [head + bytes([cmd, len(data) >> 8, len(data) & 255]) + data[:57]]
        for seq, at in enumerate(range(57, len(data), 59)):
            packets.append(head + bytes([seq]) + data[at:at + 59])
        sent = []
        for p in packets:
            sent += self.command("P " + p.ljust(64, b"\0").hex())
        reports = [bytes.fromhex(s[2:]) for s in sent if s.startswith("S ")]
        check("an answer came", len(reports) > 0)
        first = reports[0]
        length = (first[5] << 8) | first[6]
        body = first[7:]
        for seq, r in enumerate(reports[1:]):
            check("the parts of an answer are in order", r[:4] == first[:4] and r[4] == seq)
            body += r[5:]
        check("an answer is as long as it says", len(body) >= length and not any(body[length:]))
        return int.from_bytes(first[:4], "big"), first[4], body[:length]

    def open(self):
        nonce = os.urandom(8)
        channel, cmd, body = self.exchange(0xFFFFFFFF, 0x86, nonce)
        check("the key opens a channel", cmd == 0x86 and len(body) == 17 and body[:8] == nonce)
        check("it says it speaks the older kind only", body[16] & 0x04 == 0)
        self.channel = int.from_bytes(body[8:12], "big")

    def u2f(self, ins, p1, data):
        apdu = bytes([0, ins, p1, 0, 0, len(data) >> 8, len(data) & 255]) + data + b"\0\0"
        _, cmd, body = self.exchange(self.channel, 0x83, apdu)
        check("the answer is a U2F answer", cmd == 0x83 and len(body) >= 2)
        return body[:-2], (body[-2] << 8) | body[-1]

    def secrets(self):
        _, secret, count = self.command("M")[0].split()
        return bytes.fromhex(secret), int(count)


class Site:
    """A website with one user. It keeps what a real website keeps: a public key, a handle and the last count."""

    def __init__(self, name):
        self.app = hashlib.sha256(name.encode()).digest()
        self.pub = self.handle = None
        self.count = 0

    def register(self, key):
        challenge = os.urandom(32)
        body, sw = key.u2f(1, 0, challenge + self.app)
        key.wait(250)
        check("with no press, the key waits, and its light blinks", sw == 0x6985 and body == b"" and key.asking)
        key.press()
        steps = key.curve_steps
        body, sw = key.u2f(1, 0, challenge + self.app)
        check("after a press, the key registers", sw == 0x9000 and body[:1] == b"\x05")
        check("registering takes three steps of curve arithmetic", key.curve_steps - steps == 3)
        pub, n = body[1:66], body[66]
        handle, rest = body[67:67 + n], body[67 + n:]
        cert_bytes = rest[:der_length(rest)]
        cert = x509.load_der_x509_certificate(cert_bytes)              # a strict reader: any slip in the bytes stops here
        signature = rest[len(cert_bytes):]
        cert_pub = cert.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
        check("the certificate reads back as the same bytes", cert.public_bytes(serialization.Encoding.DER) == cert_bytes)
        check("the certificate is for the curve P-256", isinstance(cert.public_key().curve, ec.SECP256R1))
        check("the certificate carries the new key itself", cert_pub == pub)
        check("the certificate is signed with that key", verifies(cert_pub, cert.signature, cert.tbs_certificate_bytes))
        check("the certificate says how it was signed", cert.signature_hash_algorithm.name == "sha256")
        check("the certificate has the plain name", cert.subject.rfc4514_string() == "CN=Login Key" == cert.issuer.rfc4514_string())
        check("the certificate is in date", cert.not_valid_before_utc.year == 2025 and cert.not_valid_after_utc.year == 2049)
        check("the certificate is of the first version", cert.version == x509.Version.v1 and cert.serial_number == 1)
        check("the registration is signed", verifies(cert_pub, signature, b"\0" + self.app + challenge + handle + pub))
        check("the signature is over this website's challenge", not verifies(cert_pub, signature, b"\0" + self.app + os.urandom(32) + handle + pub))
        check("the handle has the length we say in the guide", n == 64)
        self.pub, self.handle, self.count = pub, handle, 0
        return pub, handle

    def login(self, key, press=True):
        challenge = os.urandom(32)
        request = challenge + self.app + bytes([len(self.handle)]) + self.handle
        body, sw = key.u2f(2, 7, request)
        if sw != 0x6985:
            return sw                                                  # "this handle is not mine"
        body, sw = key.u2f(2, 3, request)
        key.wait(10)
        check("with no press, the key does not sign", sw == 0x6985 and body == b"" and key.asking)
        if not press:
            return sw
        key.wait(200)
        key.press()
        steps = key.curve_steps
        body, sw = key.u2f(2, 3, request)
        check("after a press, the key signs", sw == 0x9000 and len(body) > 5)
        check("logging in takes one step of curve arithmetic", key.curve_steps - steps == 1)
        count = int.from_bytes(body[1:5], "big")
        check("it says the button was pressed", body[0] == 1)
        check("the login is signed", verifies(self.pub, body[5:], self.app + body[:5] + challenge))
        check("the signature is for this challenge only", not verifies(self.pub, body[5:], self.app + body[:5] + os.urandom(32)))
        check("the count went up", count > self.count)
        self.count = count
        body, sw = key.u2f(2, 3, request)
        check("one press gives one signature", sw == 0x6985)
        key.wait(2100)
        return 0x9000


def main():
    program = sys.argv[1]
    key = Key(program, 20261223)
    key.open()
    body, sw = key.u2f(3, 0, b"")
    check("the key gives its version", body == b"U2F_V2" and sw == 0x9000)

    # the answer the board tests itself with at every start: is it right?
    priv, pub, digest, r, s = (bytes.fromhex(v) for v in key.command("V")[0].split()[1:])
    check("known answer: the message is 'sample'", digest == hashlib.sha256(b"sample").digest())
    check("known answer: the public key belongs to the private key", public_of(priv) == pub)
    check("known answer: the signature is the one RFC 6979 gives", sign(priv, digest, deterministic=True) == r + s)
    check("known answer: the signature verifies", verifies(pub, utils.encode_dss_signature(int.from_bytes(r, "big"), int.from_bytes(s, "big")), b"sample"))

    shop, bank = Site("https://shop.example"), Site("https://bank.example")
    pub, handle = shop.register(key)

    # worked out a second way, with Python's own HMAC: the private key and the seal of the handle
    secret, count = key.secrets()
    priv = hmac.new(secret, b"\x01" + shop.app + handle[:32], hashlib.sha256).digest()
    check("the private key comes from the secret, the website and the handle", public_of(priv) == pub)
    check("the handle is sealed with the secret", hmac.new(secret, b"\x02" + shop.app + handle[:32], hashlib.sha256).digest() == handle[32:])
    check("the secret is not in what the website gets", secret not in handle and priv not in handle)
    check("a new key starts its count at zero", count == 0)

    for expected in (1, 2, 3):
        check("login %d works" % expected, shop.login(key) == 0x9000 and shop.count == expected)

    bank.register(key)
    check("two websites get two different keys", bank.pub != shop.pub and bank.handle != shop.handle)
    check("the bank can log in", bank.login(key) == 0x9000 and bank.count == 4)       # one count for the whole key

    # a website that shows another website's handle gets nothing: this is what stops a fake login page
    thief = Site("https://shop.example.evil.test")
    thief.pub, thief.handle = shop.pub, shop.handle
    check("a handle is refused for any other website", thief.login(key) == 0x6A80)
    bent = Site("https://shop.example")
    bent.pub, bent.handle = shop.pub, shop.handle[:40] + bytes([shop.handle[40] ^ 1]) + shop.handle[41:]
    check("a handle that was changed is refused", bent.login(key) == 0x6A80)
    check("no press, no signature", shop.login(key, press=False) == 0x6985)
    key.wait(2100)

    # unplugged and plugged in again
    key.command("B")
    key.open()
    check("after a restart the same key logs in", shop.login(key) == 0x9000 and shop.count == 5)
    check("the bank too", bank.login(key) == 0x9000 and bank.count == 6)

    # many registrations and logins, so signatures of every shape go through the packing
    lengths, keys, handles = set(), {shop.pub, bank.pub}, {shop.handle, bank.handle}
    for i in range(40):
        site = Site("https://site%d.example" % i)
        site.register(key)
        check("site %d logs in" % i, site.login(key) == 0x9000)
        lengths.add(len(site.handle))
        keys.add(site.pub)
        handles.add(site.handle)
    check("every handle has the same length", lengths == {64})
    check("42 websites got 42 different keys and handles", len(keys) == 42 and len(handles) == 42)
    check("the count kept going up through all of it", key.secrets()[1] == 46)

    # wipe: typed, then confirmed with the button
    key.command("W")
    key.wait(100)
    check("wipe waits for the button", key.asking and not key.wiped)
    key.press()
    check("the button confirmed it", key.wiped)
    new_secret, count = key.secrets()
    check("after a wipe the secret is a new one", new_secret != secret and count == 0)
    check("after a wipe the old registration is gone", shop.login(key) == 0x6A80)
    shop.register(key)
    check("and the key can be registered again", shop.login(key) == 0x9000 and shop.count == 1)

    key.p.stdin.write("Q\n")
    key.p.stdin.flush()
    key.p.wait(timeout=10)
    if failed:
        print("site: %d of %d checks FAILED" % (failed, checks))
        sys.exit(1)
    print("site: all %d checks passed" % checks)


main()
