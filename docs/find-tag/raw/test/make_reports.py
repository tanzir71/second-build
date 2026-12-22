"""Seals pretend location reports with the Python library "cryptography", for test_keys.mjs to open.
It follows the steps of the open tool FindMy.py, so the key tool is held against a second program.
    python make_reports.py reports.json
"""
import base64, hashlib, json, random, sys
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives import serialization

random.seed(26)
out = []
for n in range(60):
    tag = ec.generate_private_key(ec.SECP224R1())
    priv = tag.private_numbers().private_value.to_bytes(28, "big")
    adv = tag.public_key().public_numbers().x.to_bytes(28, "big")
    eph = ec.generate_private_key(ec.SECP224R1())
    point = eph.public_key().public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
    shared = eph.exchange(ec.ECDH(), tag.public_key())
    mixed = hashlib.sha256(shared + b"\x00\x00\x00\x01" + point).digest()
    lat, lon, acc = round(random.uniform(-85, 85), 6), round(random.uniform(-179, 179), 6), random.randrange(1, 200)
    seen = 1797000000 + n * 3611
    plain = int(round(lat * 1e7)).to_bytes(4, "big", signed=True) + int(round(lon * 1e7)).to_bytes(4, "big", signed=True) + bytes([acc, 0])
    sealed = AESGCM(mixed[:16]).encrypt(mixed[16:], plain, None)          # the 10 bytes, then the 16-byte tag
    head = (seen - 978307200).to_bytes(4, "big")
    data = head + (b"\x00" if n % 2 else b"") + bytes([2]) + point + sealed
    out.append({"priv": base64.b64encode(priv).decode(), "adv": base64.b64encode(adv).decode(), "hashed": base64.b64encode(hashlib.sha256(adv).digest()).decode(),
                "payload": base64.b64encode(data).decode(), "lat": lat, "lon": lon, "accuracy": acc, "seen": seen})
json.dump(out, open(sys.argv[1], "w"))
print(len(out), "reports written")
