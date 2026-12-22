// Checks of the rules of Air Serial on a computer:  g++ -std=c++17 test_serial.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/air_serial/serial_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 21;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace air;

// Reads the inside of a JSON string back into bytes, the way a browser does.
static std::vector<uint8_t> fromJson(const char *t) {
  std::vector<uint8_t> out;
  for (; *t; t++) {
    if (*t != '\\') { out.push_back((uint8_t)*t); continue; }
    t++;
    if (*t == 'u') { unsigned v = 0; sscanf(t + 1, "%4x", &v); out.push_back((uint8_t)v); t += 4; }
    else out.push_back((uint8_t)*t);
  }
  return out;
}

static Ring ring;                                            // too big for the stack

int main() {
  CHECK(speedOk(9600) && speedOk(115200) && speedOk(300) && speedOk(921600) && !speedOk(0) && !speedOk(9601) && !speedOk(2000000));

  // the newest bytes are kept, and every byte has its number
  uint8_t out[300];
  uint64_t start = 99;
  CHECK(ring.read(0, out, sizeof out, start) == 0 && start == 0 && ring.oldest() == 0);
  ring.push((const uint8_t *)"Hello", 5);
  CHECK(ring.total == 5 && ring.read(0, out, sizeof out, start) == 5 && start == 0 && !memcmp(out, "Hello", 5));
  CHECK(ring.read(3, out, sizeof out, start) == 2 && start == 3 && !memcmp(out, "lo", 2));
  CHECK(ring.read(5, out, sizeof out, start) == 0 && start == 5);
  CHECK(ring.read(900, out, sizeof out, start) == 0 && start == 5);                 // asked for bytes that are not there yet
  CHECK(ring.read(0, out, 2, start) == 2 && start == 0 && !memcmp(out, "He", 2));  // little room: the first part, and the caller asks again
  // more than fits: the oldest go, and the reader is told where the text now starts
  std::vector<uint8_t> all = {'H', 'e', 'l', 'l', 'o'};
  for (int round = 0; round < 300; round++) {
    uint8_t chunk[200];
    const size_t n = 1 + rnd() % 200;
    for (size_t i = 0; i < n; i++) { chunk[i] = (uint8_t)rnd(); all.push_back(chunk[i]); }
    ring.push(chunk, n);
  }
  CHECK(ring.total == all.size() && ring.total > KEEP && ring.oldest() == ring.total - KEEP);
  CHECK(ring.read(0, out, sizeof out, start) == sizeof out && start == ring.oldest() && !memcmp(out, all.data() + start, sizeof out));
  bool same = true;
  for (int i = 0; i < 2000 && same; i++) {
    const uint64_t from = ring.oldest() + rnd() % KEEP;
    const size_t n = ring.read(from, out, 1 + rnd() % sizeof out, start);
    same = start == from && n > 0 && !memcmp(out, all.data() + from, n);
  }
  CHECK(same);
  // a page that reads in steps gets every byte once, in order
  {
    std::vector<uint8_t> got;
    uint64_t have = ring.oldest();
    const uint64_t began = have;
    for (;;) { const size_t n = ring.read(have, out, 77, start); if (!n) break; got.insert(got.end(), out, out + n); have = start + n; }
    CHECK(got.size() == KEEP && !memcmp(got.data(), all.data() + began, KEEP));
  }

  // bytes into the text for a page: every one of the 256 comes back as itself
  {
    uint8_t every[256];
    for (int i = 0; i < 256; i++) every[i] = (uint8_t)i;
    static char text[256 * 6 + 1];
    const size_t n = jsonText(every, 256, text, sizeof text);
    CHECK(n > 256 && n == strlen(text));
    const std::vector<uint8_t> back = fromJson(text);
    CHECK(back.size() == 256 && !memcmp(back.data(), every, 256));
    bool clean = true;                                        // nothing in it can end the string early or break the line
    for (size_t i = 0; i < n; i++) clean &= (unsigned char)text[i] >= 0x20 && (unsigned char)text[i] < 0x7F && (text[i] != '"' || text[i - 1] == '\\');
    CHECK(clean);
    char small[8];
    CHECK(jsonText((const uint8_t *)"abcdefgh", 8, small, sizeof small) == 0);     // no room: nothing, and no overrun
    CHECK(jsonText((const uint8_t *)"a", 1, small, sizeof small) == 1 && !strcmp(small, "a"));
    CHECK(jsonText((const uint8_t *)"", 0, small, sizeof small) == 0 && small[0] == 0);
    char q[40];
    CHECK(jsonText((const uint8_t *)"a\"b\\c\r\n", 7, q, sizeof q) == 19 && !strcmp(q, "a\\\"b\\\\c\\u000d\\u000a"));
  }

  // line endings and hex
  {
    uint8_t e[2];
    CHECK(ending("lf", e) == 1 && e[0] == '\n' && ending("cr", e) == 1 && e[0] == '\r' && ending("crlf", e) == 2 && e[0] == '\r' && e[1] == '\n' && ending("none", e) == 0 && ending("", e) == 0);
    uint8_t b[8];
    CHECK(hexBytes("48 65 6c 6c 6f", b, sizeof b) == 5 && !memcmp(b, "Hello", 5));
    CHECK(hexBytes("48656C6c6F", b, sizeof b) == 5 && !memcmp(b, "Hello", 5));
    CHECK(hexBytes("00,ff, 7E", b, sizeof b) == 3 && b[0] == 0 && b[1] == 0xFF && b[2] == 0x7E);
    CHECK(hexBytes("", b, sizeof b) == 0 && hexBytes("  ", b, sizeof b) == 0);
    for (const char *bad : {"4", "4 8", "48 6", "zz", "0x48", "48-65", "010203040506070809"}) CHECK(hexBytes(bad, b, sizeof b) == -1);
  }

  if (failed) { printf("serial: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("serial: all %d checks passed\n", checks);
  return 0;
}
