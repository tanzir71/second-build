// Checks the key table and the texts of Type Key on a computer.
//   g++ -std=c++17 test_keys.cpp -o test_keys && ./test_keys
#include <cstdio>
#include <string>

#include "../firmware/type_key/keys_logic.h"

using namespace keys;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

static bool is(char c, uint8_t wantKey, bool wantShift) {
  uint8_t key = 0; bool shift = false;
  return keyFor(c, key, shift) && key == wantKey && shift == wantShift;
}

int main() {
  // the numbers come from the USB keyboard table, which every computer uses
  CHECK(is('a', 0x04, false) && is('z', 0x1D, false) && is('A', 0x04, true) && is('Z', 0x1D, true) && is('m', 0x10, false));
  CHECK(is('1', 0x1E, false) && is('9', 0x26, false) && is('0', 0x27, false));
  CHECK(is('\n', 0x28, false) && is('\t', 0x2B, false) && is(' ', 0x2C, false));
  CHECK(is('-', 0x2D, false) && is('=', 0x2E, false) && is('[', 0x2F, false) && is(']', 0x30, false) && is('\\', 0x31, false));
  CHECK(is(';', 0x33, false) && is('\'', 0x34, false) && is('`', 0x35, false) && is(',', 0x36, false) && is('.', 0x37, false) && is('/', 0x38, false));
  CHECK(is('_', 0x2D, true) && is('+', 0x2E, true) && is('{', 0x2F, true) && is('}', 0x30, true) && is('|', 0x31, true));
  CHECK(is(':', 0x33, true) && is('"', 0x34, true) && is('~', 0x35, true) && is('<', 0x36, true) && is('>', 0x37, true) && is('?', 0x38, true));
  CHECK(is('!', 0x1E, true) && is('@', 0x1F, true) && is('#', 0x20, true) && is('$', 0x21, true) && is('%', 0x22, true));
  CHECK(is('^', 0x23, true) && is('&', 0x24, true) && is('*', 0x25, true) && is('(', 0x26, true) && is(')', 0x27, true));

  // every character you can see on a US keyboard has exactly one key, and no two share key and shift
  bool taken[2][256] = {};
  int typeable = 0;
  for (int c = 0x20; c <= 0x7E; c++) {
    uint8_t key = 0; bool shift = false;
    CHECK(keyFor((char)c, key, shift));
    CHECK(key >= 0x04 && key <= 0x38 && key != 0x32);
    CHECK(!taken[shift][key]);
    taken[shift][key] = true;
    typeable++;
  }
  CHECK(typeable == 95);
  // and nothing else has one
  for (int c = 0; c < 256; c++) {
    if ((c >= 0x20 && c <= 0x7E) || c == '\n' || c == '\t') continue;
    uint8_t key; bool shift;
    CHECK(!keyFor((char)c, key, shift));
  }

  char out[MAX_TEXT * 2 + 1], back[MAX_TEXT * 2 + 1];
  CHECK(prepare("name@example.org", out) == 16 && std::string(out) == "name@example.org");
  CHECK(prepare("Dear Sir,\\nThank you.\\n", out) == 21 && std::string(out) == "Dear Sir,\nThank you.\n");
  CHECK(prepare("a\\tb\\\\c", out) == 5 && std::string(out) == "a\tb\\c");
  CHECK(prepare("", out) == 0);
  CHECK(prepare("caf\xc3\xa9", out) == -1);                         // é is not on a US keyboard
  CHECK(prepare("\xe0\xa6\xa8\xe0\xa6\xbe\xe0\xa6\xae", out) == -1); // nor is Bangla
  CHECK(prepare("bad \\q escape", out) == -1);
  CHECK(prepare(std::string(MAX_TEXT, 'x').c_str(), out) == MAX_TEXT);
  CHECK(prepare(std::string(MAX_TEXT + 1, 'x').c_str(), out) == -1);
  // what "list" shows can be typed back in and gives the same text
  for (const char *typed : {"name@example.org", "Dear Sir,\\nThank you.\\n", "a\\tb\\\\c", "C:\\\\Users\\\\me", "100% \"sure\" {ok} ~/x"}) {
    CHECK(prepare(typed, out) > 0);
    show(out, back);
    CHECK(std::string(back) == typed);
  }
  if (failed) { printf("keys: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("keys: all %d checks passed\n", checks);
  return 0;
}
