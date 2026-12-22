// The rules of Luck Miner, with nothing in them that needs a board: the hash, the pool's messages,
// the block header, and the check of a Bitcoin address. test/test_miner.cpp runs them on a computer.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace miner {

// ---------- SHA-256 ----------
static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
static const uint32_t START[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

static inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

// One round of 64 steps over sixteen words. The words are changed while it runs.
static inline void rounds(uint32_t s[8], uint32_t w[16]) {
  uint32_t a = s[0], b = s[1], c = s[2], d = s[3], e = s[4], f = s[5], g = s[6], h = s[7];
  for (int i = 0; i < 64; i++) {
    if (i >= 16) {
      const uint32_t x = w[(i + 1) & 15], y = w[(i + 14) & 15];
      w[i & 15] += (rotr(x, 7) ^ rotr(x, 18) ^ (x >> 3)) + w[(i + 9) & 15] + (rotr(y, 17) ^ rotr(y, 19) ^ (y >> 10));
    }
    const uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i & 15];
    const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
    h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
  }
  s[0] += a; s[1] += b; s[2] += c; s[3] += d; s[4] += e; s[5] += f; s[6] += g; s[7] += h;
}

static inline void block(uint32_t s[8], const uint8_t b[64]) {
  uint32_t w[16];
  for (int i = 0; i < 16; i++) w[i] = (uint32_t)b[i * 4] << 24 | (uint32_t)b[i * 4 + 1] << 16 | (uint32_t)b[i * 4 + 2] << 8 | b[i * 4 + 3];
  rounds(s, w);
}

// A hash that is fed in pieces, for the coinbase, which comes in four parts.
struct Sha {
  uint32_t s[8];
  uint8_t held[64];
  size_t have = 0;
  uint64_t total = 0;
  Sha() { memcpy(s, START, sizeof s); }
  void add(const uint8_t *p, size_t n) {
    total += n;
    while (n) {
      const size_t take = n < 64 - have ? n : 64 - have;
      memcpy(held + have, p, take);
      have += take; p += take; n -= take;
      if (have == 64) { block(s, held); have = 0; }
    }
  }
  void end(uint8_t out[32]) {
    const uint64_t bits = total * 8;
    const uint8_t one = 0x80, zero = 0;
    add(&one, 1);
    while (have != 56) add(&zero, 1);
    uint8_t len[8];
    for (int i = 0; i < 8; i++) len[i] = (uint8_t)(bits >> (56 - 8 * i));
    add(len, 8);
    for (int i = 0; i < 8; i++) { out[i * 4] = s[i] >> 24; out[i * 4 + 1] = s[i] >> 16; out[i * 4 + 2] = s[i] >> 8; out[i * 4 + 3] = s[i]; }
  }
};

static inline void sha256(const uint8_t *p, size_t n, uint8_t out[32]) { Sha h; h.add(p, n); h.end(out); }
static inline void twice(const uint8_t *p, size_t n, uint8_t out[32]) { uint8_t first[32]; sha256(p, n, first); sha256(first, 32, out); }

// ---------- hex ----------
static inline int hexValue(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
// Turns 2n hex letters into n bytes. False when a letter is not hex.
static inline bool unhex(const char *text, size_t n, uint8_t *out) {
  for (size_t i = 0; i < n; i++) {
    const int a = hexValue(text[i * 2]), b = a < 0 ? -1 : hexValue(text[i * 2 + 1]);
    if (b < 0) return false;
    out[i] = (uint8_t)(a << 4 | b);
  }
  return true;
}
static inline void hex(const uint8_t *p, size_t n, char *out) {
  static const char D[] = "0123456789abcdef";
  for (size_t i = 0; i < n; i++) { out[i * 2] = D[p[i] >> 4]; out[i * 2 + 1] = D[p[i] & 15]; }
  out[n * 2] = 0;
}

// ---------- a small JSON reader, enough for the pool's lines ----------
enum { OBJECT = 1, ARRAY = 2, TEXT = 3, OTHER = 4 };
const int MAX_TOKENS = 72;
struct Token { uint8_t type; int start, end, parent; };
struct Doc {
  const char *text = nullptr;
  Token t[MAX_TOKENS];
  int n = 0;
  int add(uint8_t type, int start, int end, int parent) {
    if (n == MAX_TOKENS) return -1;
    t[n] = {type, start, end, parent};
    return n++;
  }
  // Splits one line into its parts. False when the line is not JSON, or is too big for this board.
  bool read(const char *js, size_t len) {
    text = js; n = 0;
    int parent = -1;
    for (size_t i = 0; i < len; i++) {
      const char c = js[i];
      if (c == '{' || c == '[') {
        const int k = add(c == '{' ? OBJECT : ARRAY, (int)i, -1, parent);
        if (k < 0) return false;
        parent = k;
      } else if (c == '}' || c == ']') {
        int k = parent;
        while (k >= 0 && !((t[k].type == OBJECT || t[k].type == ARRAY) && t[k].end < 0)) k = t[k].parent;
        if (k < 0 || t[k].type != (c == '}' ? OBJECT : ARRAY)) return false;
        t[k].end = (int)i + 1;
        parent = t[k].parent;
      } else if (c == '"') {
        size_t j = i + 1;
        while (j < len && js[j] != '"') j += js[j] == '\\' ? 2 : 1;
        if (j >= len) return false;
        if (add(TEXT, (int)i + 1, (int)j, parent) < 0) return false;
        i = j;
      } else if (c == ':') {
        if (n == 0 || t[n - 1].type != TEXT) return false;
        parent = n - 1;                        // what follows belongs to this key
      } else if (c == ',') {
        if (parent >= 0 && t[parent].type == TEXT) parent = t[parent].parent;
      } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      } else {
        size_t j = i;
        while (j < len && !strchr(",]} \t\r\n:", js[j])) j++;
        if (add(OTHER, (int)i, (int)j, parent) < 0) return false;
        i = j - 1;
      }
    }
    for (int k = 0; k < n; k++) if (t[k].end < 0) return false;
    return n > 0 && t[0].type == OBJECT;
  }
  bool is(int k, const char *word) const { return k >= 0 && (size_t)(t[k].end - t[k].start) == strlen(word) && !strncmp(text + t[k].start, word, strlen(word)); }
  // The value that belongs to a key of an object, or -1.
  int find(int object, const char *key) const {
    if (object < 0 || t[object].type != OBJECT) return -1;
    for (int k = object + 1; k + 1 < n; k++)
      if (t[k].parent == object && t[k].type == TEXT && is(k, key) && t[k + 1].parent == k) return k + 1;
    return -1;
  }
  // Part number k of an array, or -1.
  int item(int array, int k) const {
    if (array < 0 || t[array].type != ARRAY) return -1;
    for (int i = array + 1; i < n; i++)
      if (t[i].parent == array && k-- == 0) return i;
    return -1;
  }
  int count(int array) const {
    int c = 0;
    for (int i = array + 1; array >= 0 && i < n; i++) c += t[i].parent == array;
    return c;
  }
  size_t length(int k) const { return k < 0 ? 0 : (size_t)(t[k].end - t[k].start); }
  bool copy(int k, char *out, size_t room) const {
    if (k < 0 || length(k) + 1 > room) return false;
    memcpy(out, text + t[k].start, length(k));
    out[length(k)] = 0;
    return true;
  }
  double number(int k) const {
    char b[40];
    return copy(k, b, sizeof b) ? strtod(b, nullptr) : 0;
  }
};

// ---------- a job from the pool ----------
const size_t MAX_COINBASE = 1024;       // bytes on each side of our own number
const int MAX_BRANCHES = 16;
const size_t MAX_EXTRA = 16;

struct Job {
  char id[64];
  uint8_t prev[32];                     // as the pool sends it: eight words, each back to front
  uint8_t before[MAX_COINBASE], after[MAX_COINBASE];
  size_t beforeLen = 0, afterLen = 0;
  uint8_t branch[MAX_BRANCHES][32];
  int branches = 0;
  uint8_t version[4], bits[4], time[4]; // as the pool sends them, high byte first
  char timeHex[9];
  bool clean = false;
};

struct Pool {
  uint8_t extra1[MAX_EXTRA];
  size_t extra1Len = 0, extra2Len = 4;
  double difficulty = 1;
};

// The answer to mining.subscribe: the number the pool gives this connection, and the room for our own.
static inline bool readSubscribe(const Doc &d, Pool &p) {
  const int r = d.find(0, "result"), e1 = d.item(r, 1), e2 = d.item(r, 2);
  const size_t n = d.length(e1);
  if (e1 < 0 || e2 < 0 || d.t[e1].type != TEXT || n % 2 || n / 2 > MAX_EXTRA) return false;
  if (!unhex(d.text + d.t[e1].start, n / 2, p.extra1)) return false;
  const double size = d.number(e2);
  if (size < 1 || size > MAX_EXTRA) return false;
  p.extra1Len = n / 2;
  p.extra2Len = (size_t)size;
  return true;
}

static inline bool readDifficulty(const Doc &d, Pool &p) {
  const double v = d.number(d.item(d.find(0, "params"), 0));
  if (!(v > 0) || !isfinite(v)) return false;
  p.difficulty = v;
  return true;
}

static inline bool fixedHex(const Doc &d, int k, uint8_t *out, size_t bytes) {
  return k >= 0 && d.t[k].type == TEXT && d.length(k) == bytes * 2 && unhex(d.text + d.t[k].start, bytes, out);
}
static inline bool longHex(const Doc &d, int k, uint8_t *out, size_t &bytes) {
  const size_t n = d.length(k);
  if (k < 0 || d.t[k].type != TEXT || n % 2 || n / 2 > MAX_COINBASE) return false;
  bytes = n / 2;
  return unhex(d.text + d.t[k].start, bytes, out);
}

// mining.notify: the work to do. False when a part is missing, is not hex, or is too big for this board.
static inline bool readNotify(const Doc &d, Job &j) {
  const int p = d.find(0, "params");
  if (d.count(p) < 9) return false;
  const int id = d.item(p, 0), tree = d.item(p, 4), clean = d.item(p, 8);
  if (id < 0 || d.t[id].type != TEXT || !d.length(id) || !d.copy(id, j.id, sizeof j.id)) return false;
  for (const char *c = j.id; *c; c++) if (*c == '"' || *c == '\\' || (uint8_t)*c < 0x20) return false;
  if (!fixedHex(d, d.item(p, 1), j.prev, 32) || !longHex(d, d.item(p, 2), j.before, j.beforeLen) || !longHex(d, d.item(p, 3), j.after, j.afterLen)) return false;
  if (tree < 0 || d.t[tree].type != ARRAY || d.count(tree) > MAX_BRANCHES) return false;
  j.branches = d.count(tree);
  for (int i = 0; i < j.branches; i++) if (!fixedHex(d, d.item(tree, i), j.branch[i], 32)) return false;
  if (!fixedHex(d, d.item(p, 5), j.version, 4) || !fixedHex(d, d.item(p, 6), j.bits, 4) || !fixedHex(d, d.item(p, 7), j.time, 4)) return false;
  hex(j.time, 4, j.timeHex);
  j.clean = d.is(clean, "true");
  return true;
}

// Builds the 80 bytes that get hashed. The nonce, the last four bytes, is left at zero.
static inline void header(const Job &j, const Pool &p, const uint8_t *extra2, uint8_t out[80]) {
  uint8_t root[32], first[32], pair[64];
  Sha h;
  h.add(j.before, j.beforeLen);
  h.add(p.extra1, p.extra1Len);
  h.add(extra2, p.extra2Len);
  h.add(j.after, j.afterLen);
  h.end(first);
  sha256(first, 32, root);
  for (int i = 0; i < j.branches; i++) {
    memcpy(pair, root, 32);
    memcpy(pair + 32, j.branch[i], 32);
    twice(pair, 64, root);
  }
  for (int i = 0; i < 4; i++) out[i] = j.version[3 - i];
  for (int w = 0; w < 8; w++)
    for (int i = 0; i < 4; i++) out[4 + w * 4 + i] = j.prev[w * 4 + 3 - i];
  memcpy(out + 36, root, 32);
  for (int i = 0; i < 4; i++) { out[68 + i] = j.time[3 - i]; out[72 + i] = j.bits[3 - i]; out[76 + i] = 0; }
}

// ---------- trying nonces ----------
// The first 64 bytes of the header are the same for every try, so their part of the hash is done once.
struct Work {
  uint32_t middle[8];
  uint32_t tail[3];
};
static inline void prepare(const uint8_t h[80], Work &w) {
  memcpy(w.middle, START, sizeof w.middle);
  block(w.middle, h);
  for (int i = 0; i < 3; i++) w.tail[i] = (uint32_t)h[64 + i * 4] << 24 | (uint32_t)h[65 + i * 4] << 16 | (uint32_t)h[66 + i * 4] << 8 | h[67 + i * 4];
}
// Hashes the header with this nonce. True when the hash starts with sixteen zero bits, which every share
// at a difficulty of 0.0001 or more does; only then is "out" filled in.
static inline bool tryNonce(const Work &w, uint32_t nonce, uint8_t out[32]) {
  uint32_t a[16] = {w.tail[0], w.tail[1], w.tail[2], nonce << 24 | (nonce & 0xff00) << 8 | (nonce >> 8 & 0xff00) | nonce >> 24, 0x80000000u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 640};
  uint32_t s[8];
  memcpy(s, w.middle, sizeof s);
  rounds(s, a);
  uint32_t b[16] = {s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7], 0x80000000u, 0, 0, 0, 0, 0, 0, 256};
  uint32_t t[8];
  memcpy(t, START, sizeof t);
  rounds(t, b);
  if (t[7] & 0xffff) return false;
  for (int i = 0; i < 8; i++) { out[i * 4] = t[i] >> 24; out[i * 4 + 1] = t[i] >> 16; out[i * 4 + 2] = t[i] >> 8; out[i * 4 + 3] = t[i]; }
  return true;
}

// How hard a hash was to find. 1 is the easiest block Bitcoin ever allowed.
static inline double difficultyOf(const uint8_t hash[32]) {
  double v = 0;
  for (int i = 31; i >= 0; i--) v = v * 256 + hash[i];
  return v > 0 ? 26959535291011309493156476344723991336010898738574164086137773096960.0 / v : 1e300;
}
// How hard a block is right now, from the "bits" of a job.
static inline double networkDifficulty(const uint8_t bits[4]) {
  const double part = bits[1] * 65536.0 + bits[2] * 256.0 + bits[3];
  return part > 0 ? 65535.0 / part * pow(256.0, 29 - bits[0]) : 0;
}
// Seconds one block takes on average at this many tries a second.
static inline double secondsPerBlock(double difficulty, double triesPerSecond) { return triesPerSecond > 0 ? difficulty * 4294967296.0 / triesPerSecond : 0; }

// ---------- is this a Bitcoin address? ----------
// It checks the built-in check digits, so a typing mistake is caught. It cannot tell whose address it is.
static inline bool base58Ok(const char *a) {
  static const char ABC[] = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
  uint8_t b[25] = {0};
  size_t ones = 0, len = strlen(a);
  if (len < 26 || len > 35) return false;
  while (a[ones] == '1') ones++;
  for (size_t i = 0; i < len; i++) {
    const char *at = strchr(ABC, a[i]);
    if (!at) return false;
    uint32_t carry = (uint32_t)(at - ABC);
    for (int k = 24; k >= 0; k--) { carry += 58u * b[k]; b[k] = (uint8_t)carry; carry >>= 8; }
    if (carry) return false;
  }
  size_t zeros = 0;
  while (zeros < 25 && !b[zeros]) zeros++;
  if (zeros != ones || (b[0] != 0x00 && b[0] != 0x05)) return false;
  uint8_t sum[32];
  twice(b, 21, sum);
  return !memcmp(sum, b + 21, 4);
}
static inline bool bech32Ok(const char *a) {
  static const char ABC[] = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
  static const uint32_t GEN[5] = {0x3b6a57b2, 0x26508e6d, 0x1ea119fa, 0x3d4233dd, 0x2a1462b3};
  const size_t len = strlen(a);
  if (len < 14 || len > 90) return false;
  bool lower = false, upper = false;
  uint8_t v[90];
  uint32_t chk = 1;
  auto mix = [&](uint8_t x) { const uint32_t top = chk >> 25; chk = (chk & 0x1ffffff) << 5 ^ x; for (int i = 0; i < 5; i++) if (top >> i & 1) chk ^= GEN[i]; };
  for (size_t i = 0; i < len; i++) { lower |= a[i] >= 'a' && a[i] <= 'z'; upper |= a[i] >= 'A' && a[i] <= 'Z'; }
  if (lower && upper) return false;
  if (!((a[0] == 'b' && a[1] == 'c') || (a[0] == 'B' && a[1] == 'C')) || a[2] != '1') return false;
  mix('b' >> 5); mix('c' >> 5); mix(0); mix('b' & 31); mix('c' & 31);
  const size_t n = len - 3;
  for (size_t i = 0; i < n; i++) {
    const char c = a[3 + i], l = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    const char *at = l ? strchr(ABC, l) : nullptr;
    if (!at) return false;
    v[i] = (uint8_t)(at - ABC);
    mix(v[i]);
  }
  if (n < 7 || v[0] > 16) return false;
  if (chk != (v[0] == 0 ? 1u : 0x2bc830a3u)) return false;
  uint32_t acc = 0;
  int bits = 0;
  size_t bytes = 0;
  for (size_t i = 1; i < n - 6; i++) {
    acc = acc << 5 | v[i];
    bits += 5;
    if (bits >= 8) { bits -= 8; bytes++; }
  }
  if (bits >= 5 || (acc & ((1u << bits) - 1))) return false;
  return v[0] == 0 ? bytes == 20 || bytes == 32 : bytes >= 2 && bytes <= 40;
}
static inline bool addressOk(const char *a) { return a && (a[0] == '1' || a[0] == '3' ? base58Ok(a) : bech32Ok(a)); }

}  // namespace miner
