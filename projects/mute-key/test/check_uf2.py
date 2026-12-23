"""Checks that a .uf2 file is a well-formed program for the Raspberry Pi Pico (RP2040).

    python check_uf2.py ../firmware/mute_key.uf2                  the file alone
    python check_uf2.py ../firmware/mute_key.uf2 firmware.bin     and that it holds the same bytes as your own build

It also checks that the program ends before the block where Mute Key keeps its settings.
"""
import hashlib
import struct
import sys

FLASH, FLASH_END = 0x10000000, 0x10200000
SETTINGS = FLASH_END - 4 * 4096            # the fourth block from the end
RP2040 = 0xE48BFF56

data = open(sys.argv[1], "rb").read()
assert len(data) % 512 == 0 and data, "a UF2 file is made of blocks of 512 bytes"
blocks = len(data) // 512
image = bytearray()
for i in range(blocks):
    b = data[512 * i:512 * i + 512]
    m1, m2, flags, addr, size, number, total, family = struct.unpack("<8I", b[:32])
    assert (m1, m2) == (0x0A324655, 0x9E5D5157) and struct.unpack("<I", b[508:])[0] == 0x0AB16F30, f"block {i}: wrong marks"
    assert flags & 0x2000 and family == RP2040, f"block {i}: not for the RP2040"
    assert number == i and total == blocks, f"block {i}: wrong number"
    assert size == 256 and addr == FLASH + 256 * i, f"block {i}: out of place"
    image += b[32:32 + size]
end = FLASH + len(image)
assert end <= SETTINGS, "the program runs into the block with the settings"
print(f"{blocks} blocks, {len(image) // 1024} KB, for the RP2040")
print(f"it ends {(SETTINGS - end) // 1024} KB before the block with the settings")
if len(sys.argv) > 2:
    own = open(sys.argv[2], "rb").read()
    assert bytes(image[:len(own)]) == own and not any(image[len(own):]), "the file does not hold the same bytes as the build"
    print("it holds the same bytes as the build")
print("SHA-256", hashlib.sha256(data).hexdigest())
