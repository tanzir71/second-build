// Checks of the rules of Far Chat on a computer:  g++ -std=c++17 test_chat.cpp -o t && ./t
// vectors.h holds answers from Python's hashlib and "cryptography" package. make_vectors.py writes it.
#include <initializer_list>
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/far_chat/chat_logic.h"
#include "vectors.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 77;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace chat;

static std::string hexOf(const uint8_t *p, size_t n) { std::string s; char b[3]; for (size_t i = 0; i < n; i++) { snprintf(b, sizeof b, "%02x", p[i]); s += b; } return s; }

// A street of boards. reach[a][b] says whether b hears a. Time moves in steps of one thousandth of a second.
struct Street {
  std::vector<Mesh> boards;
  std::vector<std::vector<bool>> reach;
  uint64_t now = 1000;
  int sent = 0, lossPercent = 0;
  explicit Street(int n, const uint8_t key[32], uint8_t hops = 4) : boards(n), reach(n, std::vector<bool>(n, false)) {
    for (int i = 0; i < n; i++) { const uint8_t mac[6] = {2, 0, 0, 0, 0, (uint8_t)(i + 1)}; boards[i].begin(mac, key, 1, hops, (uint16_t)rnd()); }
  }
  void line() { for (size_t i = 0; i + 1 < boards.size(); i++) reach[i][i + 1] = reach[i + 1][i] = true; }
  void all() { for (size_t a = 0; a < boards.size(); a++) for (size_t b = 0; b < boards.size(); b++) reach[a][b] = a != b; }
  void run(uint64_t ms) {
    for (const uint64_t end = now + ms; now < end; now++)
      for (size_t a = 0; a < boards.size(); a++) {
        uint8_t packet[PACKET_MAX];
        size_t len;
        while (boards[a].take(now, packet, len)) {
          sent++;
          for (size_t b = 0; b < boards.size(); b++)
            if (reach[a][b] && (int)(rnd() % 100) >= lossPercent) boards[b].receive(packet, len, now, rnd());
        }
      }
  }
  int has(int board, const char *text) const { int n = 0; for (uint32_t i = 0; i < boards[board].kept(); i++) n += !strcmp(boards[board].line(i).text, text); return n; }
};

int main() {
  // ---- the hash, against Python's hashlib
  for (const Hash &h : HASHES) { uint8_t got[32]; sha256((const uint8_t *)h.text, strlen(h.text), got); CHECK(!memcmp(got, h.want, 32)); }
  { uint8_t got[32]; sha256((const uint8_t *)"abc", 3, got); CHECK(hexOf(got, 32) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"); }
  // ---- the key of a group, against the same steps in Python
  for (const Word &w : WORDS) { uint8_t key[32]; keyFromWord(w.word, key); CHECK(!memcmp(key, w.key, 32)); }
  { uint8_t a[32], b[32]; keyFromWord("river house", a); keyFromWord("river housf", b); CHECK(memcmp(a, b, 32) != 0); }

  // ---- the lock, against Python's "cryptography" package: every length from 0 to 69 bytes and some long ones
  for (const Locked &v : LOCKED) {
    uint8_t out[280], back[264];
    lock(v.key, v.nonce, v.aad, (size_t)v.aadLen, v.plain, (size_t)v.n, out);
    CHECK(!memcmp(out, v.sealed, (size_t)v.n + 16));
    CHECK(unlock(v.key, v.nonce, v.aad, (size_t)v.aadLen, v.sealed, (size_t)v.n, back) && !memcmp(back, v.plain, (size_t)v.n));
    uint8_t bent[280];
    memcpy(bent, v.sealed, (size_t)v.n + 16);
    bent[rnd() % ((size_t)v.n + 16)] ^= (uint8_t)(1 << (rnd() % 8));                  // one changed bit anywhere is noticed
    CHECK(!unlock(v.key, v.nonce, v.aad, (size_t)v.aadLen, bent, (size_t)v.n, back));
    if (v.aadLen) { uint8_t aad[40]; memcpy(aad, v.aad, 40); aad[rnd() % v.aadLen] ^= 1; CHECK(!unlock(v.key, v.nonce, aad, (size_t)v.aadLen, v.sealed, (size_t)v.n, back)); }
  }

  // ---- text
  CHECK(textOk((const uint8_t *)"Hello, are you there?", 21) && textOk((const uint8_t *)"\xe0\xa6\xa8\xe0\xa6\xa6\xe0\xa7\x80", 9) && textOk((const uint8_t *)"caf\xc3\xa9 \xf0\x9f\x8c\x8a", 10));
  for (const char *bad : {"a\nb", "tab\there", "\x7f", "\xff", "\xc3", "\xe0\xa6", "\xc0\xaf", "\x80hello", "ok\xf5\x80\x80\x80"}) CHECK(!textOk((const uint8_t *)bad, strlen(bad)));
  CHECK(!textOk((const uint8_t *)"a\0b", 3));
  { char out[40]; CHECK(jsonText("say \"hi\" \\ \xe0\xa6\xa8", out, sizeof out) == 17 && !strcmp(out, "say \\\"hi\\\" \\\\ \xe0\xa6\xa8")); char tiny[4]; CHECK(jsonText("abcd", tiny, sizeof tiny) == 0 && jsonText("abc", tiny, sizeof tiny) == 3); }
  CHECK(Mesh::nameOk("Mina") && !Mesh::nameOk("") && !Mesh::nameOk("sixteen letters!") && Mesh::nameOk("fifteen letters") && Mesh::wordsOk("x") && !Mesh::wordsOk(""));
  CHECK(Mesh::wordsOk(std::string(200, 'a').c_str()) && !Mesh::wordsOk(std::string(201, 'a').c_str()));

  // ---- the packet
  uint8_t key[32], other[32];
  keyFromWord("the lane behind the mosque 2026", key);
  keyFromWord("another group", other);
  {
    Head h, got;
    h.kind = MESSAGE; h.hops = 4; const uint8_t mac[6] = {2, 0, 0, 0, 0, 9}; memcpy(h.origin, mac, 6); h.number = 0x00010002; h.salt = 0xBEEF;
    const uint8_t body[] = {4, 4, 'M', 'i', 'n', 'a', 'h', 'i'};
    uint8_t packet[PACKET_MAX], back[BODY_MAX];
    size_t n = 0;
    const size_t len = seal(key, h, body, sizeof body, packet, sizeof packet);
    CHECK(len == HEAD + sizeof body + TAG && packet[0] == 'F' && packet[1] == 'C' && packet[4] == 4);
    CHECK(open(key, packet, len, got, back, n) && n == sizeof body && !memcmp(back, body, n) && got.kind == MESSAGE && got.hops == 4 && got.number == 0x00010002 && got.salt == 0xBEEF && !memcmp(got.origin, mac, 6));
    CHECK(!open(other, packet, len, got, back, n));                                     // another group cannot read it
    bool anyone = false;                                                                // the text is not in the packet as it is
    for (size_t i = 0; i + 4 <= len; i++) anyone |= !memcmp(packet + i, "Mina", 4);
    CHECK(!anyone);
    int taken = 0;                                                                      // every bit but the hops is covered
    for (size_t bit = 0; bit < len * 8; bit++) {
      uint8_t bent[PACKET_MAX];
      memcpy(bent, packet, len);
      bent[bit / 8] ^= (uint8_t)(1 << (bit % 8));
      if (open(key, bent, len, got, back, n)) { taken++; if (bit / 8 != 4) { CHECK(false); break; } }
    }
    CHECK(taken == 8);
    packet[4] = 200;                                                                    // a board that lies about the hops cannot make it travel for ever
    CHECK(open(key, packet, len, got, back, n) && got.hops == HOPS_MOST);
    CHECK(!open(key, packet, HEAD + TAG - 1, got, back, n) && !open(key, packet, PACKET_MAX + 1, got, back, n));
    CHECK(seal(key, h, body, BODY_MAX + 1, packet, sizeof packet) == 0 && seal(key, h, body, 8, packet, HEAD + 8 + TAG - 1) == 0);
    CHECK(PACKET_MAX == 250);
  }

  // ---- have we had this one before?
  {
    static Seen s;
    const uint8_t a[6] = {1, 1, 1, 1, 1, 1};
    CHECK(s.fresh(a, 100, 1) && !s.fresh(a, 100, 2) && s.fresh(a, 101, 3) && s.fresh(a, 99, 4) && !s.fresh(a, 99, 5) && !s.fresh(a, 101, 6));
    CHECK(s.fresh(a, 300, 7) && !s.fresh(a, 100, 8) && !s.fresh(a, 236, 9) && s.fresh(a, 237, 10) && !s.fresh(a, 237, 11));   // more than 64 back: not taken
    CHECK(s.fresh(a, 0x00020001, 12) && !s.fresh(a, 300, 13));                          // after a restart of the sender the numbers jump up
    for (int i = 0; i < MAX_SENDERS + 5; i++) { const uint8_t m[6] = {9, 9, 9, 9, (uint8_t)(i >> 8), (uint8_t)i}; CHECK(s.fresh(m, 5, 100 + i) && !s.fresh(m, 5, 100 + i)); }
  }

  // ---- two boards that hear each other
  {
    Street st(2, key);
    st.all();
    CHECK(st.boards[0].say("Mina", "Is the water rising at your end?", st.now));
    st.run(2000);
    CHECK(st.has(1, "Is the water rising at your end?") == 1 && st.has(0, "Is the water rising at your end?") == 1);
    const Line &mine = st.boards[0].line(0), &theirs = st.boards[1].line(0);
    CHECK(mine.mine && mine.passed == 1 && !theirs.mine && theirs.through == 0 && !strcmp(theirs.name, "Mina") && theirs.n == 1);
    CHECK(st.sent == 3);                                                                // said twice, passed on once
    st.boards[0].hello(st.now); st.boards[1].hello(st.now);
    st.run(100);
    CHECK(st.boards[0].inReach(st.now) == 1 && st.boards[1].inReach(st.now) == 1);
    st.run(NEAR_FOR_MS);
    CHECK(st.boards[0].inReach(st.now) == 0);                                           // silent for long enough: not in reach any more
    CHECK(!st.boards[0].say("", "x", st.now) && !st.boards[0].say("Mina", "", st.now) && !st.boards[0].say("Mina", "line\nbreak", st.now));
  }

  // ---- a street of eight boards in a row, each hearing only its neighbours
  for (int hops = 0; hops <= 6; hops++) {
    Street st(8, key, (uint8_t)hops);
    st.line();
    st.boards[0].say("Karim", "Road is closed at the bridge", st.now);
    st.run(5000);
    bool right = true;
    for (int b = 1; b < 8; b++) {
      const int want = b <= hops + 1 ? 1 : 0;                                          // it reaches as many boards further as it has hops
      right &= st.has(b, "Road is closed at the bridge") == want;
      if (want) right &= st.boards[b].line(0).through == b - 1;
    }
    CHECK(right);
    CHECK(st.sent == 2 + (hops < 7 ? hops : 7));                                        // nobody passes a message on twice
    CHECK(st.boards[0].line(0).passed == (hops ? 1 : 0));
  }

  // ---- twelve boards that all hear each other: no storm
  {
    Street st(12, key);
    st.all();
    st.boards[3].say("Rina", "Power is back here", st.now);
    st.run(3000);
    bool once = true;
    for (int b = 0; b < 12; b++) once &= st.has(b, "Power is back here") == 1;
    CHECK(once && st.sent == 2 + 11 && st.boards[3].line(0).passed == 11);
    st.run(60000);
    CHECK(st.sent == 13);                                                               // and then it is quiet
  }

  // ---- a board of another group hears everything and shows nothing, and passes nothing on
  {
    Street st(3, key);
    st.line();
    const uint8_t mac[6] = {2, 0, 0, 0, 0, 2};
    st.boards[1].begin(mac, other, 1, 4, 5);
    st.boards[0].say("Mina", "only for us", st.now);
    st.run(3000);
    CHECK(st.boards[1].kept() == 0 && st.boards[1].refused == 2 && st.has(2, "only for us") == 0 && st.sent == 2);
  }

  // ---- a recorded packet played back later is not shown again
  {
    Street st(2, key);
    st.all();
    st.boards[0].say("Mina", "once", st.now);
    uint8_t packet[PACKET_MAX];
    size_t len = 0;
    CHECK(st.boards[0].take(st.now, packet, len));
    CHECK(st.boards[1].receive(packet, len, st.now, 1) == Mesh::SHOWN);
    for (int i = 0; i < 50; i++) CHECK(st.boards[1].receive(packet, len, st.now + 1000 * i, 1) == Mesh::NOTHING);
    CHECK(st.has(1, "once") == 1);
  }

  // ---- a bad radio: four of ten packets lost, twenty boards in a row, 40 messages
  {
    Street st(20, key, 8);
    st.line();
    st.lossPercent = 40;
    int arrived = 0, twice = 0;
    for (int m = 0; m < 40; m++) {
      char text[24];
      snprintf(text, sizeof text, "message %d", m);
      st.boards[m % 20].say("Sim", text, st.now);
      st.run(4000);
      for (int b = 0; b < 20; b++) { const int n = st.has(b, text); arrived += n > 0; twice += n > 1; }
    }
    CHECK(twice == 0);
    CHECK(arrived > 40 * 3 && arrived < 40 * 20);                                       // some get through, not all. No count is promised
    printf("  with 4 of 10 packets lost, a message reached %.1f of 20 boards on average\n", arrived / 40.0);
  }

  // ---- the list keeps the newest forty
  {
    Street st(2, key);
    st.all();
    for (int m = 0; m < 55; m++) { char text[24]; snprintf(text, sizeof text, "number %d", m); CHECK(st.boards[0].say("A", text, st.now)); st.run(1500); }
    CHECK(st.boards[1].kept() == (uint32_t)KEEP && st.boards[1].shown == 55 && !strcmp(st.boards[1].line(0).text, "number 15") && !strcmp(st.boards[1].line(39).text, "number 54") && st.boards[1].line(39).n == 55);
    // typing faster than the radio sends: the board says no, and loses nothing it took
    int taken = 0;
    for (int m = 0; m < 30; m++) taken += st.boards[0].say("A", "fast", st.now);
    CHECK(taken == WAITING / 2);
    st.run(3000);
    CHECK(st.has(1, "fast") == WAITING / 2);
  }

  // ---- numbers are never used twice, also across restarts
  {
    Mesh a;
    const uint8_t mac[6] = {2, 0, 0, 0, 0, 1};
    a.begin(mac, key, 7, 4, 1);
    a.say("A", "x", 0);
    a.hello(0);
    CHECK(a.number == 0x00070002 && a.starts() == 7);
    a.number = 0x0007FFFF;
    a.hello(0);
    CHECK(a.starts() == 8);                                                             // the board saves this, so the next start begins above it
    a.number = 0xFFFFFFFF;
    uint8_t p[PACKET_MAX]; size_t len;
    while (a.take(10000, p, len)) {}
    CHECK(!a.say("A", "x", 0));                                                         // out of numbers: it stops rather than use one twice
  }

  // ---- noise and damaged packets never get in and never break anything
  {
    Street st(2, key);
    st.all();
    st.boards[0].say("Mina", "real", st.now);
    uint8_t packet[PACKET_MAX], junk[PACKET_MAX + 8];
    size_t len = 0;
    st.boards[0].take(st.now, packet, len);
    int got = 0;
    for (int i = 0; i < 200000; i++) {
      size_t n = rnd() % sizeof junk;
      if (i % 2) { n = len; memcpy(junk, packet, len); for (int k = 1 + rnd() % 3; k > 0; k--) { size_t at = rnd() % len; if (at == 4) at = 5; junk[at] ^= (uint8_t)(1 + rnd() % 255); } }
      else { for (size_t k = 0; k < n; k++) junk[k] = (uint8_t)rnd(); if (n > 3) { junk[0] = 'F'; junk[1] = 'C'; junk[2] = VERSION; junk[3] = MESSAGE; } }
      got += st.boards[1].receive(junk, n, st.now, rnd()) != Mesh::NOTHING;
    }
    CHECK(got == 0 && st.boards[1].kept() == 0);
  }

  if (failed) { printf("chat: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("chat: all %d checks passed\n", checks);
  return 0;
}
