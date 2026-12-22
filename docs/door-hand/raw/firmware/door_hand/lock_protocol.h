// The remote link. No Arduino code in here, so a normal computer can test it:
// see ../../test/test_protocol.cpp and ../../test/test_remote.mjs
//
// The message server in the middle is not trusted. It cannot open the door,
// replay an old message, change an answer, or read which command was sent.
//
//   phone -> lock   H|session                             "hello"
//   lock  -> phone  N|session|nonce                       a random number, good once, for 30 seconds
//   phone -> lock   C|session|key number|sealed|mac       the command
//   lock  -> phone  R|session|sealed|mac                  the result
//
// mac    = HMAC-SHA256(key, "C|lock id|session|nonce|key number|sealed")   (or "R|lock id|session|nonce|sealed")
// sealed = text, padded with zeros, XOR HMAC-SHA256(key, "KC|nonce")       (or "KR|nonce")
#pragma once
#include <stdint.h>
#include <string.h>
#include <string>

namespace lockproto {

typedef void (*Hmac)(const uint8_t *key, size_t keyLen, const uint8_t *msg, size_t len, uint8_t out[32]);
static const int KEYS = 4, SLOTS = 6, KEY_BYTES = 16;
static const uint32_t NONCE_MS = 30000;

inline std::string hex(const uint8_t *b, size_t n) {
  static const char d[] = "0123456789abcdef";
  std::string s;
  for (size_t i = 0; i < n; i++) { s += d[b[i] >> 4]; s += d[b[i] & 15]; }
  return s;
}

inline bool unhex(const std::string &s, uint8_t *out, size_t n) {
  if (s.size() != n * 2) return false;
  for (size_t i = 0; i < s.size(); i++) {
    const char c = s[i];
    const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (v < 0) return false;
    out[i / 2] = (uint8_t)(i % 2 ? (out[i / 2] | v) : (v << 4));
  }
  return true;
}

// Compares in the same time whether the first or the last byte is wrong.
inline bool same(const uint8_t *a, const uint8_t *b, size_t n) {
  uint8_t d = 0;
  for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i];
  return d == 0;
}

class Link {
 public:
  Link(Hmac h, uint32_t (*rnd)()) : hmac_(h), random_(rnd) {}

  std::string lockId;

  void setKey(int i, const uint8_t *k) { memcpy(keys_[i], k, KEY_BYTES); has_[i] = true; }
  void removeKey(int i) { memset(keys_[i], 0, KEY_BYTES); has_[i] = false; }
  bool hasKey(int i) const { return has_[i]; }

  // Returns the answer, or an empty string to stay silent.
  // act() is only called for a command with a correct, fresh signature.
  template <typename Act>
  std::string handle(const std::string &in, uint32_t now, Act act) {
    if (in.size() > 200) return "";
    std::string p[5];
    const int n = split(in, p, 5);
    if (n == 2 && p[0] == "H" && isSession(p[1])) return hello(p[1], now);
    if (n == 5 && p[0] == "C" && isSession(p[1])) return command(p, now, act);
    return "";
  }

 private:
  struct Slot { std::string session; std::string nonce; uint32_t at = 0; bool used = true; };
  Slot slots_[SLOTS];
  uint8_t keys_[KEYS][KEY_BYTES] = {};
  bool has_[KEYS] = {};
  Hmac hmac_;
  uint32_t (*random_)();

  static int split(const std::string &s, std::string *out, int max) {
    int n = 0;
    size_t from = 0;
    for (;;) {
      const size_t bar = s.find('|', from);
      if (n == max) return -1;
      out[n++] = s.substr(from, bar == std::string::npos ? bar : bar - from);
      if (bar == std::string::npos) return n;
      from = bar + 1;
    }
  }

  static bool isSession(const std::string &s) {
    if (s.size() != 8) return false;
    for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
  }

  std::string hello(const std::string &session, uint32_t now) {
    Slot *s = &slots_[0];
    for (Slot &x : slots_) {                         // reuse a finished slot, else the oldest
      if (x.used || now - x.at > NONCE_MS) { s = &x; break; }
      if (now - x.at > now - s->at) s = &x;
    }
    uint8_t b[16];
    for (int i = 0; i < 16; i += 4) { const uint32_t r = random_(); memcpy(b + i, &r, 4); }
    s->session = session;
    s->nonce = hex(b, 16);
    s->at = now;
    s->used = false;
    return "N|" + session + "|" + s->nonce;
  }

  void mac(const uint8_t *key, const std::string &m, uint8_t out[32]) const {
    hmac_(key, KEY_BYTES, (const uint8_t *)m.data(), m.size(), out);
  }

  void seal(const uint8_t *key, const char *label, const std::string &nonce, uint8_t *text, size_t n) const {
    uint8_t pad[32];
    mac(key, std::string(label) + "|" + nonce, pad);
    for (size_t i = 0; i < n; i++) text[i] ^= pad[i];
  }

  template <typename Act>
  std::string command(const std::string *p, uint32_t now, Act act) {
    Slot *s = nullptr;
    for (Slot &x : slots_) if (!x.used && x.session == p[1] && now - x.at <= NONCE_MS) s = &x;
    if (!s) return "";
    s->used = true;                                  // one try per nonce, right or wrong
    if (p[2].size() != 1 || p[2][0] < '0' || p[2][0] >= '0' + KEYS) return "";
    const int k = p[2][0] - '0';
    uint8_t body[8], given[32], real[32];
    if (!has_[k] || !unhex(p[3], body, 8) || !unhex(p[4], given, 32)) return "";
    mac(keys_[k], "C|" + lockId + "|" + p[1] + "|" + s->nonce + "|" + p[2] + "|" + p[3], real);
    if (!same(given, real, 32)) return "";
    seal(keys_[k], "KC", s->nonce, body, 8);
    const std::string nonce = s->nonce, session = p[1], cmd((const char *)body, strnlen((const char *)body, 8));
    const std::string result = act(cmd, k);
    uint8_t text[32] = {};
    memcpy(text, result.data(), result.size() < 32 ? result.size() : 32);
    seal(keys_[k], "KR", nonce, text, 32);
    const std::string sealed = hex(text, 32);
    mac(keys_[k], "R|" + lockId + "|" + session + "|" + nonce + "|" + sealed, real);
    return "R|" + session + "|" + sealed + "|" + hex(real, 32);
  }
};

}  // namespace lockproto
