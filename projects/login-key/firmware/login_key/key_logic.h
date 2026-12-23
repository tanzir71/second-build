// The rules of Login Key, with nothing in them that needs a real board.
// So the same file runs on the Pico and in the checks on a computer.
//
// It speaks FIDO U2F (also called CTAP1): the older, simple kind of security key.
// A website asks the key to make a key pair once, and to sign a number each time you log in.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace key {

// ---------------------------------------------------------------- SHA-256 and HMAC
struct Sha256 {
  uint32_t h[8];
  uint64_t total;
  uint8_t block[64];
  size_t fill;

  static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

  void init() {
    static const uint32_t start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(h, start, sizeof(h));
    total = 0;
    fill = 0;
  }

  void mix(const uint8_t* p) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
        0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
        0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
        0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
        0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = ((uint32_t)p[4 * i] << 24) | ((uint32_t)p[4 * i + 1] << 16) | ((uint32_t)p[4 * i + 2] << 8) | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
      uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }

  void update(const uint8_t* data, size_t n) {
    total += n;
    while (n) {
      size_t take = 64 - fill < n ? 64 - fill : n;
      memcpy(block + fill, data, take);
      fill += take; data += take; n -= take;
      if (fill == 64) { mix(block); fill = 0; }
    }
  }

  void finish(uint8_t out[32]) {
    uint64_t bits = total * 8;
    uint8_t pad[72] = {0x80};
    size_t n = (fill < 56 ? 56 : 120) - fill;
    for (int i = 0; i < 8; i++) pad[n + i] = (uint8_t)(bits >> (56 - 8 * i));
    update(pad, n + 8);
    for (int i = 0; i < 8; i++) { out[4 * i] = (uint8_t)(h[i] >> 24); out[4 * i + 1] = (uint8_t)(h[i] >> 16); out[4 * i + 2] = (uint8_t)(h[i] >> 8); out[4 * i + 3] = (uint8_t)h[i]; }
  }
};

inline void sha256(const uint8_t* data, size_t n, uint8_t out[32]) {
  Sha256 s;
  s.init();
  s.update(data, n);
  s.finish(out);
}

struct Hmac {
  Sha256 inner;
  uint8_t outerKey[64];

  void init(const uint8_t* k, size_t n) {
    uint8_t block[64] = {0};
    if (n > 64) sha256(k, n, block); else memcpy(block, k, n);
    uint8_t innerKey[64];
    for (int i = 0; i < 64; i++) { innerKey[i] = block[i] ^ 0x36; outerKey[i] = block[i] ^ 0x5c; }
    inner.init();
    inner.update(innerKey, 64);
  }
  void update(const uint8_t* data, size_t n) { inner.update(data, n); }
  void finish(uint8_t out[32]) {
    uint8_t first[32];
    inner.finish(first);
    Sha256 outer;
    outer.init();
    outer.update(outerKey, 64);
    outer.update(first, 32);
    outer.finish(out);
  }
};

// Compares without stopping at the first difference, so the time taken tells nothing.
inline bool sameBytes(const uint8_t* a, const uint8_t* b, size_t n) {
  uint8_t diff = 0;
  for (size_t i = 0; i < n; i++) diff |= a[i] ^ b[i];
  return diff == 0;
}

// Overwrites a secret. The volatile pointer keeps a compiler from skipping it.
inline void scrub(uint8_t* p, size_t n) {
  volatile uint8_t* v = p;
  while (n--) *v++ = 0;
}

// ---------------------------------------------------------------- numbers of the two protocols
const int REPORT = 64;                 // one USB message
const size_t MAX_MESSAGE = 7609;       // the longest message the protocol allows: 57 + 128 * 59
const uint32_t BROADCAST = 0xFFFFFFFF;

enum : uint8_t { CMD_PING = 0x81, CMD_MSG = 0x83, CMD_LOCK = 0x84, CMD_INIT = 0x86, CMD_WINK = 0x88, CMD_CBOR = 0x90, CMD_CANCEL = 0x91, CMD_ERROR = 0xBF };
enum : uint8_t { ERR_INVALID_CMD = 0x01, ERR_INVALID_PAR = 0x02, ERR_INVALID_LEN = 0x03, ERR_INVALID_SEQ = 0x04, ERR_MSG_TIMEOUT = 0x05, ERR_CHANNEL_BUSY = 0x06, ERR_INVALID_CHANNEL = 0x0B, ERR_OTHER = 0x7F };
enum : uint8_t { CAP_WINK = 0x01 };
enum : uint8_t { INS_REGISTER = 0x01, INS_AUTHENTICATE = 0x02, INS_VERSION = 0x03 };
enum : uint8_t { P1_CHECK_ONLY = 0x07, P1_SIGN = 0x03, P1_SIGN_NO_TOUCH = 0x08 };
enum : uint16_t { SW_OK = 0x9000, SW_NEED_TOUCH = 0x6985, SW_WRONG_DATA = 0x6A80, SW_WRONG_P1 = 0x6A86, SW_WRONG_LENGTH = 0x6700, SW_CLA = 0x6E00, SW_INS = 0x6D00, SW_BROKEN = 0x6F00 };

const uint32_t MESSAGE_MS = 3000;      // a message in several parts has to be whole within this time
const uint32_t ASK_MS = 2000;          // a press counts only this long after a website last asked
const uint32_t TOUCH_MS = 3000;        // and a press is used up or forgotten within this time
const uint32_t WIPE_MS = 10000;        // how long "wipe" waits for the press that confirms it
const uint32_t WINK_MS = 2000;
const size_t HANDLE = 64;              // the length of what a website keeps for us

// ---------------------------------------------------------------- small helpers, checked one by one
// A private key has to be a number from 1 up to the size of the curve less 1.
inline bool validScalar(const uint8_t v[32]) {
  static const uint8_t ORDER[32] = {0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                    0xBC, 0xE6, 0xFA, 0xAD, 0xA7, 0x17, 0x9E, 0x84, 0xF3, 0xB9, 0xCA, 0xC2, 0xFC, 0x63, 0x25, 0x51};
  bool zero = true;
  for (int i = 0; i < 32; i++) if (v[i]) zero = false;
  if (zero) return false;
  for (int i = 0; i < 32; i++) {
    if (v[i] < ORDER[i]) return true;
    if (v[i] > ORDER[i]) return false;
  }
  return false;                        // equal to the size of the curve: not allowed
}

// The two halves of a signature, packed the way websites expect (DER). At most 72 bytes.
inline size_t derSignature(const uint8_t r[32], const uint8_t s[32], uint8_t* out) {
  size_t at = 2;
  for (int which = 0; which < 2; which++) {
    const uint8_t* v = which ? s : r;
    size_t skip = 0;
    while (skip < 31 && v[skip] == 0) skip++;
    bool pad = (v[skip] & 0x80) != 0;  // a leading zero keeps the number from reading as negative
    size_t n = 32 - skip + (pad ? 1 : 0);
    out[at++] = 0x02;
    out[at++] = (uint8_t)n;
    if (pad) out[at++] = 0;
    memcpy(out + at, v + skip, 32 - skip);
    at += 32 - skip;
  }
  out[0] = 0x30;
  out[1] = (uint8_t)(at - 2);
  return at;
}

// The part of a certificate that gets signed. It is the same every time, apart from the public key at its end.
const size_t TBS_LENGTH = 185;
inline void certificateBody(const uint8_t pub[65], uint8_t out[TBS_LENGTH]) {
  static const uint8_t HEAD[120] = {
      0x30, 0x81, 0xB6,                                                              // 182 bytes follow
      0x02, 0x01, 0x01,                                                              // serial number 1
      0x30, 0x0A, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02,        // signed with ECDSA and SHA-256
      0x30, 0x14, 0x31, 0x12, 0x30, 0x10, 0x06, 0x03, 0x55, 0x04, 0x03, 0x0C, 0x09,  // issued by: the name
      'L', 'o', 'g', 'i', 'n', ' ', 'K', 'e', 'y',
      0x30, 0x1E, 0x17, 0x0D, '2', '5', '0', '1', '0', '1', '0', '0', '0', '0', '0', '0', 'Z',   // from 1 January 2025
      0x17, 0x0D, '4', '9', '1', '2', '3', '1', '2', '3', '5', '9', '5', '9', 'Z',                // to the end of 2049
      0x30, 0x14, 0x31, 0x12, 0x30, 0x10, 0x06, 0x03, 0x55, 0x04, 0x03, 0x0C, 0x09,  // issued to: the same name
      'L', 'o', 'g', 'i', 'n', ' ', 'K', 'e', 'y',
      0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01,  // a public key on the curve P-256
      0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00};
  memcpy(out, HEAD, sizeof(HEAD));
  memcpy(out + sizeof(HEAD), pub, 65);
}

// The whole certificate: the body, how it was signed, and the signature. At most 276 bytes.
inline size_t certificateWrap(const uint8_t tbs[TBS_LENGTH], const uint8_t* signature, size_t signatureLength, uint8_t* out) {
  static const uint8_t HOW[12] = {0x30, 0x0A, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02};
  size_t inside = TBS_LENGTH + sizeof(HOW) + 3 + signatureLength, at = 0;
  out[at++] = 0x30;
  if (inside < 128) out[at++] = (uint8_t)inside;
  else if (inside < 256) { out[at++] = 0x81; out[at++] = (uint8_t)inside; }
  else { out[at++] = 0x82; out[at++] = (uint8_t)(inside >> 8); out[at++] = (uint8_t)inside; }
  memcpy(out + at, tbs, TBS_LENGTH); at += TBS_LENGTH;
  memcpy(out + at, HOW, sizeof(HOW)); at += sizeof(HOW);
  out[at++] = 0x03;
  out[at++] = (uint8_t)(signatureLength + 1);
  out[at++] = 0x00;
  memcpy(out + at, signature, signatureLength); at += signatureLength;
  return at;
}
const size_t MAX_CERTIFICATE = 4 + TBS_LENGTH + 12 + 3 + 72;

// A known answer, from RFC 6979 A.2.5. The board works it out at every start, to prove its own arithmetic.
namespace known {
const uint8_t PRIVATE[32] = {0xC9, 0xAF, 0xA9, 0xD8, 0x45, 0xBA, 0x75, 0x16, 0x6B, 0x5C, 0x21, 0x57, 0x67, 0xB1, 0xD6, 0x93,
                             0x4E, 0x50, 0xC3, 0xDB, 0x36, 0xE8, 0x9B, 0x12, 0x7B, 0x8A, 0x62, 0x2B, 0x12, 0x0F, 0x67, 0x21};
const uint8_t PUBLIC[65] = {0x04,
                            0x60, 0xFE, 0xD4, 0xBA, 0x25, 0x5A, 0x9D, 0x31, 0xC9, 0x61, 0xEB, 0x74, 0xC6, 0x35, 0x6D, 0x68,
                            0xC0, 0x49, 0xB8, 0x92, 0x3B, 0x61, 0xFA, 0x6C, 0xE6, 0x69, 0x62, 0x2E, 0x60, 0xF2, 0x9F, 0xB6,
                            0x79, 0x03, 0xFE, 0x10, 0x08, 0xB8, 0xBC, 0x99, 0xA4, 0x1A, 0xE9, 0xE9, 0x56, 0x28, 0xBC, 0x64,
                            0xF2, 0xF1, 0xB2, 0x0C, 0x2D, 0x7E, 0x9F, 0x51, 0x77, 0xA3, 0xC2, 0x94, 0xD4, 0x46, 0x22, 0x99};
const char MESSAGE[] = "sample";
const uint8_t R[32] = {0xEF, 0xD4, 0x8B, 0x2A, 0xAC, 0xB6, 0xA8, 0xFD, 0x11, 0x40, 0xDD, 0x9C, 0xD4, 0x5E, 0x81, 0xD6,
                       0x9D, 0x2C, 0x87, 0x7B, 0x56, 0xAA, 0xF9, 0x91, 0xC3, 0x4D, 0x0E, 0xA8, 0x4E, 0xAF, 0x37, 0x16};
const uint8_t S[32] = {0xF7, 0xCB, 0x1C, 0x94, 0x2D, 0x65, 0x7C, 0x41, 0xD4, 0x36, 0xC7, 0xA1, 0xB6, 0xE2, 0x9F, 0x65,
                       0xF3, 0xE9, 0x00, 0xDB, 0xB9, 0xAF, 0xF4, 0x06, 0x4D, 0xC4, 0xAB, 0x2F, 0x84, 0x3A, 0xCD, 0xA8};
}  // namespace known

// ---------------------------------------------------------------- what the key keeps, in three blocks of flash
// Block 0: the one secret everything is made from.
// Blocks 1 and 2: the count of logins. One bit is used up per login, so a block lasts 30,720 logins
// before the other block takes over. A power cut at any moment leaves the count where it was or one further on.
const uint32_t SECTOR = 4096, PAGE = 256;
const uint32_t TICKS = (SECTOR - PAGE) * 8;

template <class Hw>
class Vault {
 public:
  explicit Vault(Hw& h) : hw(h) {}

  bool loadSecret(uint8_t secret[32]) {
    uint8_t page[PAGE], check[32];
    hw.flashRead(0, page, PAGE);
    if (memcmp(page, "KEY1", 4) != 0) return false;
    sha256(page + 4, 32, check);
    if (memcmp(page + 36, check, 4) != 0) return false;
    memcpy(secret, page + 4, 32);
    return true;
  }

  bool makeSecret(uint8_t secret[32]) {
    uint8_t page[PAGE], check[32];
    memset(page, 0xFF, PAGE);
    memcpy(page, "KEY1", 4);
    hw.random(page + 4, 32);
    sha256(page + 4, 32, check);
    memcpy(page + 36, check, 4);
    hw.flashErase(0);
    hw.flashWrite(0, page);
    scrub(page, PAGE);
    return loadSecret(secret);
  }

  // Reads both counting blocks and remembers the one that is further on.
  void scan() {
    current = 0;
    count = 0;
    ticks = 0;
    for (uint32_t s = 1; s <= 2; s++) {
      uint32_t base, used;
      if (!blockState(s, &base, &used)) continue;
      if (!current || base + used > count) { current = s; count = base + used; ticks = used; }
    }
  }

  uint32_t counter() const { return count; }

  // One step on, written to flash before anybody sees the new number. False if the flash did not take it.
  bool bump(uint32_t* value) {
    if (!current) {                                           // a fresh key: start block 1 at zero
      if (!startBlock(1, 0)) return false;
      scan();
      if (!current) return false;
    }
    if (ticks < TICKS) {
      const uint32_t pages = SECTOR / PAGE - 1;
      uint32_t offset = 0;
      uint8_t page[PAGE], back[PAGE];
      size_t i = PAGE;
      for (uint32_t tried = 0; tried < pages && i == PAGE; tried++) {   // the page with the next unused bit, as a rule the first one tried
        offset = current * SECTOR + PAGE + ((ticks / 8 / PAGE + tried) % pages) * PAGE;
        hw.flashRead(offset, page, PAGE);
        i = 0;
        while (i < PAGE && page[i] == 0) i++;
      }
      if (i == PAGE) { scan(); return false; }                // the flash and our count disagree: read it again
      page[i] &= (uint8_t)(page[i] - 1);                      // clears the lowest bit that is still set
      hw.flashWrite(offset, page);
      hw.flashRead(offset, back, PAGE);
      if (memcmp(page, back, PAGE) != 0) { scan(); return false; }
      ticks++;
      count++;
    } else {                                                  // this block is full: the other one takes over
      uint32_t other = 3 - current, base, used;
      if (!startBlock(other, count + 1)) return false;
      if (!blockState(other, &base, &used) || base + used != count + 1) return false;
      current = other;
      ticks = used;
      count = base + used;
    }
    *value = count;
    return true;
  }

  void wipe() {
    for (uint32_t s = 0; s < 3; s++) hw.flashErase(s);
    scan();
  }

 private:
  Hw& hw;
  uint32_t current = 0, count = 0, ticks = 0;

  bool startBlock(uint32_t s, uint32_t base) {
    uint8_t page[PAGE];
    memset(page, 0xFF, PAGE);
    memcpy(page, "CNT1", 4);
    for (int i = 0; i < 4; i++) { page[4 + i] = (uint8_t)(base >> (8 * i)); page[8 + i] = (uint8_t)~(base >> (8 * i)); }
    hw.flashErase(s);
    hw.flashWrite(s * SECTOR, page);
    uint32_t got, used;
    return blockState(s, &got, &used) && got == base && used == 0;
  }

  // A block counts only if its first page is whole: the number is stored twice, once with every bit turned over.
  // A write or an erase that was cut short can never make such a pair by accident.
  bool blockState(uint32_t s, uint32_t* base, uint32_t* used) {
    uint8_t page[PAGE];
    hw.flashRead(s * SECTOR, page, PAGE);
    if (memcmp(page, "CNT1", 4) != 0) return false;
    uint32_t value = 0, check = 0;
    for (int i = 0; i < 4; i++) { value |= (uint32_t)page[4 + i] << (8 * i); check |= (uint32_t)page[8 + i] << (8 * i); }
    if (value != (uint32_t)~check) return false;
    uint32_t zeros = 0;
    for (uint32_t p = 1; p < SECTOR / PAGE; p++) {
      hw.flashRead(s * SECTOR + p * PAGE, page, PAGE);
      for (uint32_t i = 0; i < PAGE; i++) {
        uint8_t v = (uint8_t)~page[i];
        while (v) { zeros++; v &= (uint8_t)(v - 1); }
      }
    }
    *base = value;
    *used = zeros;
    return true;
  }
};

// ---------------------------------------------------------------- the key itself
// Hw has to offer:
//   bool publicKey(const uint8_t priv[32], uint8_t pub[65])
//   bool sign(const uint8_t priv[32], const uint8_t hash[32], uint8_t r[32], uint8_t s[32])
//   void random(uint8_t* to, size_t n)
//   void flashRead(uint32_t at, uint8_t* to, size_t n)   void flashErase(uint32_t block)   void flashWrite(uint32_t at, const uint8_t* page)
//   void send(const uint8_t* report)                      one message of 64 bytes to the computer
template <class Hw>
class Key {
 public:
  explicit Key(Hw& h) : hw(h), vault(h) {}

  // statistics, for the status line
  uint32_t registered = 0, logins = 0, refused = 0;
  bool broken = true;
  bool fresh = false;                  // true when this start made a new secret

  // Loads the secret, or makes one on a new board. False if the flash does not hold it.
  bool begin() {
    fresh = false;
    broken = false;
    if (!vault.loadSecret(secret)) {
      if (!vault.makeSecret(secret)) { broken = true; return false; }
      fresh = true;
    }
    vault.scan();
    return true;
  }

  uint32_t counter() const { return vault.counter(); }
  bool asking(uint32_t now) const { return (asked && now - askedAt <= ASK_MS) || (wipeArmed && now - wipeAt <= WIPE_MS); }
  bool winking(uint32_t now) const { return wink && now - winkAt <= WINK_MS; }

  // "wipe" was typed: the next press of the button within ten seconds erases everything.
  void armWipe(uint32_t now) { wipeArmed = true; wipeAt = now; }
  bool wiped = false;                  // set once a wipe has happened, for the caller to report

  // Call this often, with the time in milliseconds and whether the button is down.
  void tick(uint32_t now, bool down) {
    bool pressed = down && !wasDown;
    wasDown = down;
    if (wipeArmed && now - wipeAt > WIPE_MS) wipeArmed = false;
    if (asked && now - askedAt > ASK_MS) asked = false;
    if (touched && now - touchAt > TOUCH_MS) touched = false;
    if (wink && now - winkAt > WINK_MS) wink = false;
    if (pressed) {
      if (wipeArmed) {
        wipeArmed = false;
        vault.wipe();
        scrub(secret, 32);
        touched = false;
        asked = false;
        wiped = true;
        begin();
      } else if (asked) {              // a press with nobody asking is ignored
        touched = true;
        touchAt = now;
      }
    }
    if (assembling && now - startedAt > MESSAGE_MS) {
      assembling = false;
      error(busyChannel, ERR_MSG_TIMEOUT);
    }
  }

  // One message of 64 bytes from the computer.
  void packet(const uint8_t* in, uint32_t now) {
    uint32_t channel = ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) | ((uint32_t)in[2] << 8) | in[3];
    if (channel == 0) { error(channel, ERR_INVALID_CHANNEL); return; }
    if (in[4] & 0x80) {                                       // the start of a message
      uint8_t cmd = in[4];
      size_t length = ((size_t)in[5] << 8) | in[6];
      if (assembling && channel != busyChannel) { error(channel, ERR_CHANNEL_BUSY); return; }
      if (assembling) {                                       // the same program starts again in the middle
        assembling = false;
        if (cmd != CMD_INIT) { error(channel, ERR_INVALID_SEQ); return; }
      }
      if (channel == BROADCAST && cmd != CMD_INIT) { error(channel, ERR_INVALID_CHANNEL); return; }
      if (channel != BROADCAST && !(channel >= 1 && channel < nextChannel)) { error(channel, ERR_INVALID_CHANNEL); return; }
      if (length > MAX_MESSAGE) { error(channel, ERR_INVALID_LEN); return; }
      size_t take = length < 57 ? length : 57;
      memcpy(message, in + 7, take);
      have = take;
      need = length;
      command = cmd;
      if (have >= need) { handle(channel, now); return; }
      assembling = true;
      busyChannel = channel;
      sequence = 0;
      startedAt = now;
      return;
    }
    if (!assembling || channel != busyChannel) return;        // a stray middle part: ignored
    if (in[4] != sequence) { assembling = false; error(channel, ERR_INVALID_SEQ); return; }
    sequence++;
    size_t take = need - have < 59 ? need - have : 59;
    memcpy(message + have, in + 5, take);
    have += take;
    if (have >= need) { assembling = false; handle(channel, now); }
  }

 private:
  Hw& hw;
  Vault<Hw> vault;
  uint8_t secret[32] = {0};
  uint8_t message[MAX_MESSAGE];
  uint8_t reply[1 + 65 + 1 + HANDLE + MAX_CERTIFICATE + 72 + 2];
  size_t have = 0, need = 0;
  uint8_t command = 0, sequence = 0;
  bool assembling = false;
  uint32_t busyChannel = 0, startedAt = 0, nextChannel = 1;
  bool wasDown = false, asked = false, touched = false, wipeArmed = false, wink = false;
  uint32_t askedAt = 0, touchAt = 0, wipeAt = 0, winkAt = 0;

  void respond(uint32_t channel, uint8_t cmd, const uint8_t* data, size_t length) {
    uint8_t out[REPORT];
    size_t sent = 0;
    for (int part = 0; part == 0 || sent < length; part++) {
      memset(out, 0, REPORT);
      out[0] = (uint8_t)(channel >> 24); out[1] = (uint8_t)(channel >> 16); out[2] = (uint8_t)(channel >> 8); out[3] = (uint8_t)channel;
      size_t room, at;
      if (part == 0) { out[4] = cmd; out[5] = (uint8_t)(length >> 8); out[6] = (uint8_t)length; at = 7; room = 57; }
      else { out[4] = (uint8_t)(part - 1); at = 5; room = 59; }
      size_t take = length - sent < room ? length - sent : room;
      if (take) memcpy(out + at, data + sent, take);
      sent += take;
      hw.send(out);
    }
  }

  void error(uint32_t channel, uint8_t code) { respond(channel, CMD_ERROR, &code, 1); }

  void handle(uint32_t channel, uint32_t now) {
    switch (command) {
      case CMD_INIT: {
        if (need != 8) { error(channel, ERR_INVALID_LEN); return; }
        uint32_t given = channel;
        if (channel == BROADCAST) {
          if (nextChannel == BROADCAST) nextChannel = 1;      // four thousand million programs later
          given = nextChannel++;
        }
        uint8_t out[17];
        memcpy(out, message, 8);
        out[8] = (uint8_t)(given >> 24); out[9] = (uint8_t)(given >> 16); out[10] = (uint8_t)(given >> 8); out[11] = (uint8_t)given;
        out[12] = 2;                   // version of the protocol
        out[13] = 0; out[14] = 1; out[15] = 0;   // our own version: 0.1.0
        out[16] = CAP_WINK;            // no CBOR: this key speaks the older kind only
        respond(channel, CMD_INIT, out, sizeof(out));
        return;
      }
      case CMD_PING:
        respond(channel, CMD_PING, message, need);
        return;
      case CMD_WINK:
        wink = true;
        winkAt = now;
        respond(channel, CMD_WINK, message, 0);
        return;
      case CMD_MSG: {
        size_t n = u2f(now);
        respond(channel, CMD_MSG, reply, n);
        return;
      }
      default:
        error(channel, ERR_INVALID_CMD);
    }
  }

  // A press of the button is good for one answer.
  bool takeTouch(uint32_t now) {
    if (touched && now - touchAt <= TOUCH_MS) {
      touched = false;
      asked = false;
      return true;
    }
    asked = true;                      // somebody is waiting: the light blinks
    askedAt = now;
    return false;
  }

  void mac(uint8_t kind, const uint8_t* app, const uint8_t* nonce, uint8_t out[32]) {
    Hmac h;
    h.init(secret, 32);
    h.update(&kind, 1);
    h.update(app, 32);
    h.update(nonce, 32);
    h.finish(out);
    scrub((uint8_t*)&h, sizeof(h));
  }

  size_t status(size_t at, uint16_t sw) {
    if (sw != SW_OK && sw != SW_NEED_TOUCH) refused++;
    reply[at] = (uint8_t)(sw >> 8);
    reply[at + 1] = (uint8_t)sw;
    return at + 2;
  }

  size_t u2f(uint32_t now) {
    const uint8_t* a = message;
    size_t length = need, lc = 0;
    const uint8_t* data = a;
    if (length < 4) return status(0, SW_WRONG_LENGTH);
    if (a[0] != 0) return status(0, SW_CLA);
    bool fine = true;
    if (length == 4 || length == 5) lc = 0;                                               // no data
    else if (a[4] != 0) { lc = a[4]; data = a + 5; fine = length == 5 + lc || length == 6 + lc; }   // the short form
    else if (length == 7) lc = 0;
    else if (length > 7) { lc = ((size_t)a[5] << 8) | a[6]; data = a + 7; fine = length == 7 + lc || length == 9 + lc; }   // the long form
    else fine = false;
    if (!fine) return status(0, SW_WRONG_LENGTH);
    switch (a[1]) {
      case INS_VERSION:
        if (lc != 0) return status(0, SW_WRONG_LENGTH);
        memcpy(reply, "U2F_V2", 6);
        return status(6, SW_OK);
      case INS_REGISTER: return enroll(data, lc, now);
      case INS_AUTHENTICATE: return login(a[2], data, lc, now);
      default: return status(0, SW_INS);
    }
  }

  // A website asks for a new key pair. data: 32 bytes it made up, then 32 bytes that name the website.
  size_t enroll(const uint8_t* data, size_t lc, uint32_t now) {
    if (broken) return status(0, SW_BROKEN);
    if (lc != 64) return status(0, SW_WRONG_LENGTH);
    if (!takeTouch(now)) return status(0, SW_NEED_TOUCH);
    const uint8_t *challenge = data, *app = data + 32;
    uint8_t nonce[32], priv[32], pub[65], handle[HANDLE], digest[32], r[32], s[32], tbs[TBS_LENGTH], sig[72];
    bool made = false;
    for (int tries = 0; tries < 8 && !made; tries++) {
      hw.random(nonce, 32);
      mac(1, app, nonce, priv);
      made = validScalar(priv) && hw.publicKey(priv, pub) && pub[0] == 0x04;
    }
    if (!made) { scrub(priv, 32); return status(0, SW_BROKEN); }
    memcpy(handle, nonce, 32);
    mac(2, app, nonce, handle + 32);

    size_t at = 0;
    reply[at++] = 0x05;
    memcpy(reply + at, pub, 65); at += 65;
    reply[at++] = (uint8_t)HANDLE;
    memcpy(reply + at, handle, HANDLE); at += HANDLE;

    // The certificate carries this very key and is signed with it. So it tells a website nothing
    // that could link two accounts, and nothing about who made the key.
    certificateBody(pub, tbs);
    sha256(tbs, TBS_LENGTH, digest);
    if (!hw.sign(priv, digest, r, s)) { scrub(priv, 32); return status(0, SW_BROKEN); }
    at += certificateWrap(tbs, sig, derSignature(r, s, sig), reply + at);

    Sha256 h;
    uint8_t zero = 0;
    h.init();
    h.update(&zero, 1);
    h.update(app, 32);
    h.update(challenge, 32);
    h.update(handle, HANDLE);
    h.update(pub, 65);
    h.finish(digest);
    bool ok = hw.sign(priv, digest, r, s);
    scrub(priv, 32);
    if (!ok) return status(0, SW_BROKEN);
    at += derSignature(r, s, reply + at);
    registered++;
    return status(at, SW_OK);
  }

  // A website asks for a signature. data: 32 bytes it made up, 32 bytes that name it, then what it kept for us.
  size_t login(uint8_t p1, const uint8_t* data, size_t lc, uint32_t now) {
    if (broken) return status(0, SW_BROKEN);
    if (lc < 65 || lc != 65 + (size_t)data[64]) return status(0, SW_WRONG_LENGTH);
    if (p1 != P1_CHECK_ONLY && p1 != P1_SIGN && p1 != P1_SIGN_NO_TOUCH) return status(0, SW_WRONG_P1);
    const uint8_t *challenge = data, *app = data + 32, *handle = data + 65;
    uint8_t tag[32], priv[32], digest[32], r[32], s[32];
    bool ours = false;
    if (data[64] == HANDLE) {
      mac(2, app, handle, tag);
      ours = sameBytes(tag, handle + 32, 32);
    }
    if (!ours) return status(0, SW_WRONG_DATA);              // made by another key, or for another website
    if (p1 == P1_CHECK_ONLY) return status(0, SW_NEED_TOUCH);   // by the rules, this answer means "yes, it is mine"
    if (!takeTouch(now)) return status(0, SW_NEED_TOUCH);    // this key never signs without a press, whatever is asked
    uint32_t count = 0;
    if (!vault.bump(&count)) return status(0, SW_BROKEN);

    size_t at = 0;
    reply[at++] = 0x01;                // "somebody pressed the button"
    reply[at++] = (uint8_t)(count >> 24); reply[at++] = (uint8_t)(count >> 16); reply[at++] = (uint8_t)(count >> 8); reply[at++] = (uint8_t)count;
    Sha256 h;
    h.init();
    h.update(app, 32);
    h.update(reply, 5);
    h.update(challenge, 32);
    h.finish(digest);
    mac(1, app, handle, priv);
    bool ok = hw.sign(priv, digest, r, s);
    scrub(priv, 32);
    if (!ok) return status(0, SW_BROKEN);
    at += derSignature(r, s, reply + at);
    logins++;
    return status(at, SW_OK);
  }
};

}  // namespace key
