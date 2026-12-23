// Login Key as a program on a computer, for test_site.py to talk to.
//   g++ -std=c++17 sim_key.cpp -o sim_key
// It reads one command a line and answers in lines, ending with a line that holds a single dot.
//   P <128 hex digits>   one USB message for the key          T <milliseconds> <0 or 1>   time passes, with the button up or down
//   B                    unplug and plug in again             W                           the "wipe" command was typed
//   M                    show the secret and the count (a real key never does)            V   show the known answer the board tests itself with
// The two steps of curve arithmetic are asked of the caller, with a line that starts with K or G.
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "../firmware/login_key/key_logic.h"

static std::string hex(const uint8_t* p, size_t n) {
  std::string s;
  char two[3];
  for (size_t i = 0; i < n; i++) { snprintf(two, sizeof two, "%02x", p[i]); s += two; }
  return s;
}
static bool unhex(const char* text, uint8_t* out, size_t n) {
  for (size_t i = 0; i < n; i++) {
    unsigned v;
    if (sscanf(text + 2 * i, "%2x", &v) != 1) return false;
    out[i] = (uint8_t)v;
  }
  return true;
}
static bool askCaller(const std::string& question, uint8_t* out, size_t n) {
  char line[400];
  printf("%s\n", question.c_str());
  fflush(stdout);
  if (!fgets(line, sizeof line, stdin) || line[0] == '-') return false;
  return unhex(line, out, n);
}

struct Board {
  uint8_t flash[3 * key::SECTOR];
  uint32_t state;
  explicit Board(uint32_t seed) : state(seed) { for (auto& b : flash) b = 0xFF; }
  bool publicKey(const uint8_t priv[32], uint8_t pub[65]) { return askCaller("K " + hex(priv, 32), pub, 65); }
  bool sign(const uint8_t priv[32], const uint8_t hash[32], uint8_t r[32], uint8_t s[32]) {
    uint8_t both[64];
    if (!askCaller("G " + hex(priv, 32) + " " + hex(hash, 32), both, 64)) return false;
    memcpy(r, both, 32);
    memcpy(s, both + 32, 32);
    return true;
  }
  void random(uint8_t* to, size_t n) {
    for (size_t i = 0; i < n; i++) { state ^= state << 13; state ^= state >> 17; state ^= state << 5; to[i] = (uint8_t)(state >> 11); }
  }
  void flashRead(uint32_t at, uint8_t* to, size_t n) { memcpy(to, flash + at, n); }
  void flashErase(uint32_t block) { memset(flash + block * key::SECTOR, 0xFF, key::SECTOR); }
  void flashWrite(uint32_t at, const uint8_t* page) { for (uint32_t i = 0; i < key::PAGE; i++) flash[at + i] &= page[i]; }
  void send(const uint8_t* report) { printf("S %s\n", hex(report, key::REPORT).c_str()); }
};

int main(int argc, char** argv) {
  static Board board(argc > 1 ? (uint32_t)strtoul(argv[1], nullptr, 10) | 1u : 2463534242u);
  key::Key<Board>* k = new key::Key<Board>(board);
  k->begin();
  uint32_t now = 0;
  char line[400];
  while (fgets(line, sizeof line, stdin)) {
    if (line[0] == 'P') {
      uint8_t in[key::REPORT];
      if (unhex(line + 2, in, key::REPORT)) k->packet(in, now);
    } else if (line[0] == 'T') {
      unsigned ms = 0, down = 0;
      sscanf(line + 2, "%u %u", &ms, &down);
      now += ms;
      k->tick(now, down != 0);
      printf("L %d %d\n", k->asking(now) ? 1 : 0, k->wiped ? 1 : 0);
    } else if (line[0] == 'B') {
      delete k;
      k = new key::Key<Board>(board);
      k->begin();
    } else if (line[0] == 'W') {
      k->armWipe(now);
    } else if (line[0] == 'M') {
      printf("M %s %u\n", hex(board.flash + 4, 32).c_str(), (unsigned)k->counter());
    } else if (line[0] == 'V') {
      uint8_t digest[32];
      key::sha256((const uint8_t*)key::known::MESSAGE, strlen(key::known::MESSAGE), digest);
      printf("V %s %s %s %s %s\n", hex(key::known::PRIVATE, 32).c_str(), hex(key::known::PUBLIC, 65).c_str(), hex(digest, 32).c_str(),
             hex(key::known::R, 32).c_str(), hex(key::known::S, 32).c_str());
    } else if (line[0] == 'Q') {
      break;
    }
    printf(".\n");
    fflush(stdout);
  }
  delete k;
  return 0;
}
