// g++ -std=c++17 test_protocol.cpp -lcrypto -o /tmp/t && /tmp/t
// With the argument "serve" it plays the lock: one message per line in, one answer per line out.
#include <openssl/hmac.h>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <random>
#include "../firmware/door_hand/lock_protocol.h"
using namespace lockproto;

static void hm(const uint8_t *k, size_t kl, const uint8_t *m, size_t n, uint8_t out[32]) {
  unsigned len = 32;
  HMAC(EVP_sha256(), k, (int)kl, m, n, out, &len);
}
static uint32_t rnd() { static std::random_device d; return d(); }
static int fails = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static const uint8_t KEY[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static const uint8_t OTHER[16] = {9};
static const std::string ID = "a1b2c3d4e5f6";

static std::string phone(const uint8_t *key, const std::string &session, const std::string &nonce, const std::string &cmd, int slot = 0) {
  uint8_t pad[32], body[8] = {}, m[32];
  memcpy(body, cmd.data(), cmd.size());
  const std::string l = "KC|" + nonce;
  hm(key, 16, (const uint8_t *)l.data(), l.size(), pad);
  for (int i = 0; i < 8; i++) body[i] ^= pad[i];
  const std::string s = hex(body, 8), k = std::to_string(slot), t = "C|" + ID + "|" + session + "|" + nonce + "|" + k + "|" + s;
  hm(key, 16, (const uint8_t *)t.data(), t.size(), m);
  return "C|" + session + "|" + k + "|" + s + "|" + hex(m, 32);
}

int main(int argc, char **argv) {
  Link link(hm, rnd);
  link.lockId = ID;
  link.setKey(0, KEY);
  if (argc > 1) {
    bool locked = false;
    std::string line;
    while (std::getline(std::cin, line)) {
      const uint32_t now = (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
      std::cout << link.handle(line, now, [&](const std::string &c, int) -> std::string {
        if (c == "lock") locked = true; else if (c == "unlock") locked = false; else if (c != "state") return "err unknown";
        return locked ? "ok locked closed" : "ok unlocked closed";
      }) << std::endl;
    }
    return 0;
  }

  int acted = 0;
  std::string last;
  auto act = [&](const std::string &c, int) -> std::string { ++acted; last = c; return "ok locked closed"; };
  auto nonceOf = [](const std::string &n) { return n.size() == 43 ? n.substr(11) : std::string(); };

  std::string n = nonceOf(link.handle("H|0000aaaa", 1000, act));
  CHECK(n.size() == 32);
  const std::string good = phone(KEY, "0000aaaa", n, "unlock");
  const std::string r = link.handle(good, 2000, act);
  CHECK(acted == 1 && last == "unlock" && r.rfind("R|0000aaaa|", 0) == 0);
  CHECK(good.find("unlock") == std::string::npos && r.find("locked") == std::string::npos);        // the server cannot read it
  CHECK(link.handle(good, 2100, act).empty() && acted == 1);                                         // replay
  n = nonceOf(link.handle("H|0000aaab", 3000, act));
  CHECK(link.handle(good, 3100, act).empty() && acted == 1);                                         // old command, new session open
  CHECK(link.handle(phone(OTHER, "0000aaab", n, "unlock"), 3200, act).empty() && acted == 1);        // wrong key
  CHECK(link.handle(phone(KEY, "0000aaab", n, "unlock"), 3300, act).empty() && acted == 1);          // that nonce is spent
  n = nonceOf(link.handle("H|0000aaac", 4000, act));
  CHECK(link.handle(phone(KEY, "0000aaac", n, "unlock"), 34001, act).empty() && acted == 1);         // too late
  n = nonceOf(link.handle("H|0000aaad", 40000, act));
  std::string t = phone(KEY, "0000aaad", n, "lock");
  t[13] = t[13] == '0' ? '1' : '0';                                                                  // one changed character
  CHECK(link.handle(t, 40100, act).empty() && acted == 1);
  n = nonceOf(link.handle("H|0000aaae", 50000, act));
  CHECK(link.handle(phone(KEY, "0000aaae", n, "lock", 1), 50100, act).empty() && acted == 1);        // key slot that is empty
  n = nonceOf(link.handle("H|0000aaaf", 60000, act));
  link.removeKey(0);
  CHECK(link.handle(phone(KEY, "0000aaaf", n, "lock"), 60100, act).empty() && acted == 1);           // removed key
  link.setKey(0, KEY);
  Link two(hm, rnd); two.lockId = "ffffffffffff"; two.setKey(0, KEY);                                 // same key, other lock
  n = nonceOf(two.handle("H|0000aab0", 1000, act));
  CHECK(two.handle(phone(KEY, "0000aab0", n, "lock"), 1100, act).empty() && acted == 1);
  n = nonceOf(link.handle("H|0000aab1", 0xFFFFFF00u, act));                                          // milliseconds counter wraps
  CHECK(!link.handle(phone(KEY, "0000aab1", n, "state"), 500, act).empty() && acted == 2);
  std::string first;
  for (int i = 0; i < 40; i++) { char s[9]; snprintf(s, 9, "%08x", i); const std::string x = link.handle(std::string("H|") + s, 70000 + i, act); if (!i) first = x; }
  CHECK(link.handle(phone(KEY, "00000000", nonceOf(first), "lock"), 70100, act).empty() && acted == 2);  // pushed out, fails shut
  for (const char *junk : {"", "|", "||||||||", "H", "H|", "H|ZZZZZZZZ", "C|0000aaaa", "C|0000aaaa|0|zz|zz", "N|0000aaaa|00", "R|1|2|3"})
    CHECK(link.handle(junk, 1, act).empty());
  CHECK(link.handle(std::string(5000, 'H'), 1, act).empty() && acted == 2);
  std::mt19937 g(7);
  for (int i = 0; i < 200000; i++) { std::string s = i % 2 ? "C|" : ""; for (int k = g() % 60; k > 0; k--) s += "0123456789abcdef|CHNR"[g() % 21]; link.handle(s, i, act); }
  CHECK(acted == 2);
  printf("protocol: %d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
