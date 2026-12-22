// Checks of the rules of Find Tag on a computer:  g++ -std=c++17 test_find.cpp -o t && ./t
#include <stdio.h>
#include <string>
#include "../firmware/find_tag/find_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 4711;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
static std::string hexStr(const uint8_t *p, int n) { char b[80]; findtag::hexOf(p, n, b); return b; }
static std::string base64(const uint8_t *p, int n) {
  static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string s;
  for (int i = 0; i < n; i += 3) {
    const uint32_t v = p[i] << 16 | (i + 1 < n ? p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
    s += A[v >> 18]; s += A[v >> 12 & 63]; s += i + 1 < n ? A[v >> 6 & 63] : '='; s += i + 2 < n ? A[v & 63] : '=';
  }
  return s;
}

int main() {
  using namespace findtag;
  uint8_t key[KEY_BYTES], back[KEY_BYTES], adv[ADVERT_BYTES], addr[6];
  // one key, written out, so that the key tool for the computer can be held against the same bytes
  const char *hexKey = "b4f1c2d3e4f5061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5b";
  CHECK(readKey(hexKey, key) && hexStr(key, KEY_BYTES) == hexKey);
  address(key, addr);
  CHECK(hexStr(addr, 6) == "f4f1c2d3e4f5");                       // b4 with its two top bits set
  advert(key, 0, adv);
  CHECK(hexStr(adv, ADVERT_BYTES) == "1eff4c00121900061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5b0200");
  CHECK(adv[0] == 30 && adv[29] == 0xb4 >> 6);
  advert(key, 2, adv);
  CHECK(adv[6] == 0x80);
  CHECK(readKey("tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlKWw==", back) && !memcmp(key, back, KEY_BYTES));   // the same key in base64
  CHECK(readKey("tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlKWw", back) && !memcmp(key, back, KEY_BYTES));     // without the = signs
  CHECK(readKey("  tPHC0-T1BhcoOUpbbH2On6CxwtPk9QYXKDlKWw==\r\n", back) && !memcmp(key, back, KEY_BYTES)); // the web-safe alphabet, and spaces
  CHECK(readKey("B4F1C2D3E4F5061728394A5B6C7D8E9FA0B1C2D3E4F5061728394A5B", back) && !memcmp(key, back, KEY_BYTES));

  // what must be refused, and a refused key leaves the old one alone
  const char *bad[] = {"", " ", "hello", "b4f1c2d3e4f5061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5", "b4f1c2d3e4f5061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5b00",
                       "g4f1c2d3e4f5061728394a5b6c7d8e9fa0b1c2d3e4f5061728394a5b", "tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlKW", "tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlKWx==",
                       "tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlKWwAA", "tPHC0+T1Bhco OUpbbH2On6CxwtPk9QYXKDlKWw==", "tPHC0+T1BhcoOUpbbH2On6CxwtPk9QYXKDlK!w==",
                       "00000000000000000000000000000000000000000000000000000000", "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=="};
  memset(back, 0x5a, sizeof back);
  for (const char *b : bad) { CHECK(!readKey(b, back)); }
  CHECK(!readKey(nullptr, back));
  for (int i = 0; i < KEY_BYTES; i++) CHECK(back[i] == 0x5a);

  // any key: hex and base64 read back the same, and the message carries all of it
  for (int n = 0; n < 20000; n++) {
    for (int i = 0; i < KEY_BYTES; i++) key[i] = (uint8_t)rnd();
    if (n < 4) key[0] = (uint8_t)(n << 6 | (key[0] & 0x3f));       // each value of the two top bits
    bool ok = readKey(hexStr(key, KEY_BYTES).c_str(), back) && !memcmp(key, back, KEY_BYTES);
    ok = ok && readKey(base64(key, KEY_BYTES).c_str(), back) && !memcmp(key, back, KEY_BYTES);
    address(key, addr);
    advert(key, (uint8_t)(n & 3), adv);
    keyFrom(addr, adv, back);
    ok = ok && !memcmp(key, back, KEY_BYTES) && (addr[0] & 0xC0) == 0xC0 && adv[4] == 0x12 && adv[5] == 0x19 && adv[30] == 0 && adv[6] == (uint8_t)((n & 3) << 6);
    if (!ok) { CHECK(false); break; }
  }
  checks++;

  // noise never crashes the reader and never gives a key by accident
  int taken = 0;
  char junk[80];
  for (int n = 0; n < 300000; n++) {
    const int len = rnd() % 70;
    for (int i = 0; i < len; i++) junk[i] = (char)(rnd() % 3 ? "0123456789abcdefABCDEF+/=-_ ghXYZ"[rnd() % 33] : (char)(rnd() & 0xff));
    junk[len] = 0;
    if (readKey(junk, back)) taken++;
  }
  CHECK(taken < 50);
  printf("of 300,000 lines of noise, %d happened to be a key of the right length\n", taken);

  if (failed) { printf("find tag: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("find tag: all %d checks passed\n", checks);
  return 0;
}
