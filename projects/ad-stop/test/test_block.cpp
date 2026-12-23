// Checks of the rules of Ad Stop on a computer:  g++ -std=c++17 -O2 test_block.cpp -o t && ./t
// The flash is a pretend one that behaves like the real kind: writing can only clear bits, erasing sets them,
// and the power can be cut in the middle of anything.
#include <algorithm>
#include <initializer_list>
#include <set>
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/ad_stop/block_logic.h"
#include "../firmware/ad_stop/built_in.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 7;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace adstop;

struct Flash {
  std::vector<uint8_t> mem;
  long ops = 0, cutAt = -1;
  bool dead = false, broken = false;
  explicit Flash(uint32_t bytes) : mem(bytes, 0xFF) {}
  uint32_t bytes() const { return (uint32_t)mem.size(); }
  uint32_t look(uint32_t at) const { uint32_t v; memcpy(&v, &mem[at], 4); return v; }
  bool cutNow = false;
  bool step() {                                    // false from the moment the power is gone
    if (dead) return false;
    if (cutAt >= 0 && ops++ >= cutAt) { dead = true; cutNow = true; return false; }
    return true;
  }
  bool put(uint32_t at, uint32_t v) {
    if (broken) return false;
    const bool whole = step();
    if (cutNow) {                                  // the write the power cut fell into: half of it got through
      cutNow = false;
      uint16_t h; memcpy(&h, &mem[at], 2);
      h &= (uint16_t)v; memcpy(&mem[at], &h, 2);
    }
    if (!whole) return true;                       // the board would not know
    uint32_t old; memcpy(&old, &mem[at], 4);
    old &= v; memcpy(&mem[at], &old, 4);
    return true;
  }
  bool wipe(uint32_t from, uint32_t n) {
    if (broken) return false;
    for (uint32_t s = from; s < from + n; s += 4096) {
      if (step()) memset(&mem[s], 0xFF, 4096);
      cutNow = false;
    }
    return true;
  }
};

struct NoBig { bool has(const char *) const { return false; } };
struct SetBig { std::set<std::string> in; bool has(const char *n) const { return in.count(n) > 0; } };

// a question as a device sends it
static std::vector<uint8_t> ask(const char *name, uint16_t type, uint16_t id = 0x1234, bool rd = true, bool edns = false, uint16_t klass = 1) {
  std::vector<uint8_t> p = {(uint8_t)(id >> 8), (uint8_t)id, (uint8_t)(rd ? 1 : 0), 0, 0, 1, 0, 0, 0, 0, 0, (uint8_t)(edns ? 1 : 0)};
  for (const char *s = name; *s;) {
    const char *e = strchr(s, '.');
    const size_t l = e ? (size_t)(e - s) : strlen(s);
    p.push_back((uint8_t)l);
    p.insert(p.end(), s, s + l);
    s += l + (e ? 1 : 0);
  }
  p.push_back(0);
  p.push_back((uint8_t)(type >> 8)); p.push_back((uint8_t)type); p.push_back((uint8_t)(klass >> 8)); p.push_back((uint8_t)klass);
  if (edns) for (uint8_t b : {0, 0, 41, 4, 208, 0, 0, 0, 0, 0, 0}) p.push_back(b);
  return p;
}

// an answer, read by a second and simpler reader than the one in the rules
struct Answer { bool ok = false; int rcode = -1, answers = -1, type = 0, klass = 0, dataLen = 0; uint32_t ttl = 0; bool zeros = false, sameQuestion = false, ra = false, qr = false, rd = false; uint16_t id = 0; };
static Answer readAnswer(const std::vector<uint8_t> &q, const uint8_t *r, int n) {
  Answer a;
  if (n < 12) return a;
  a.id = (uint16_t)(r[0] << 8 | r[1]); a.qr = r[2] & 0x80; a.rd = r[2] & 1; a.ra = r[3] & 0x80; a.rcode = r[3] & 15;
  a.answers = r[6] << 8 | r[7];
  if ((r[4] << 8 | r[5]) != 1 || r[8] || r[9] || r[10] || r[11]) return a;
  int at = 12;
  while (at < n && r[at]) at += r[at] + 1;
  at += 5;
  if (at > n) return a;
  a.sameQuestion = at <= (int)q.size() && memcmp(r + 12, q.data() + 12, at - 12) == 0;
  if (a.answers == 0) { a.ok = at == n; return a; }
  if (a.answers != 1 || at + 12 > n || r[at] != 0xC0 || r[at + 1] != 0x0C) return a;
  a.type = r[at + 2] << 8 | r[at + 3]; a.klass = r[at + 4] << 8 | r[at + 5];
  a.ttl = (uint32_t)r[at + 6] << 24 | r[at + 7] << 16 | r[at + 8] << 8 | r[at + 9];
  a.dataLen = r[at + 10] << 8 | r[at + 11];
  if (at + 12 + a.dataLen != n) return a;
  a.zeros = true;
  for (int i = 0; i < a.dataLen; i++) a.zeros = a.zeros && r[at + 12 + i] == 0;
  a.ok = true;
  return a;
}

struct Sent { bool device; uint32_t ip; uint16_t port; uint8_t via; std::vector<uint8_t> data; };
struct Net {
  std::vector<Sent> out;
  uint16_t next = 100;
  bool stuck = false;
  void toDevice(uint32_t ip, uint16_t port, const uint8_t *d, int n) { out.push_back({true, ip, port, 0, std::vector<uint8_t>(d, d + n)}); }
  void toService(uint8_t via, const uint8_t *d, int n) { out.push_back({false, 0, 0, via, std::vector<uint8_t>(d, d + n)}); }
  uint16_t random16() { return stuck ? 100 : next++; }
};

static std::string madeUp(uint32_t i, const char *tail = ".example") {
  char b[64];
  snprintf(b, sizeof b, "n%u.ads%u%s", i, i % 977, tail);
  return b;
}

int main() {
  char name[MAX_NAME + 1];

  // ---- names as people type them, and as lists give them
  CHECK(tidy("Example.COM", name) == 11 && !strcmp(name, "example.com"));
  CHECK(tidy("  ads.example.com.", name) && !strcmp(name, "ads.example.com"));
  CHECK(tidy("a-b_c.d1.e", name) && !strcmp(name, "a-b_c.d1.e"));
  CHECK(tidy("one two", name) && !strcmp(name, "one"));
  for (const char *bad : {"", " ", ".", ".com", "a..b", "http://a.b", "a.b/c", "a b.c/d", "<b>.com", "a.b:80", "caf\xC3\xA9.fr", "*.a.b", "a@b.c"}) {
    const int n = tidy(bad, name);
    CHECK(n == 0 || !strcmp(bad, "a b.c/d"));
  }
  { std::string l(63, 'a'); CHECK(tidy((l + ".com").c_str(), name) == 67); CHECK(tidy((l + "a.com").c_str(), name) == 0); }
  { std::string big; while (big.size() < 250) big += "abcdefgh."; big.resize(249); big += ".com"; CHECK(tidy(big.c_str(), name) == 253); big += "m"; CHECK(tidy(big.c_str(), name) == 0); }
  CHECK(worthListing("a.b") && !worthListing("localhost") && !worthListing("x.localdomain") && !worthListing("printer.local") && !worthListing("a.localhost"));

  // ---- the mark of a name: 300,000 names, no two alike
  {
    std::set<uint64_t> seen;
    for (uint32_t i = 0; i < 300000; i++) seen.insert(mark(madeUp(i).c_str()));
    CHECK(seen.size() == 300000);
    CHECK(mark("a.b") != mark("a.c") && mark("") != mark("a") && mark("ab") != mark("ba"));
  }

  // ---- reading a question
  {
    Question q;
    auto p = ask("Ads.Example.COM", TYPE_A, 0xBEEF, true);
    CHECK(readQuestion(p.data(), (int)p.size(), q) && !strcmp(q.name, "ads.example.com") && q.type == TYPE_A && q.klass == 1 && q.id == 0xBEEF && q.rd && q.end == (int)p.size());
    p = ask("x.y", TYPE_AAAA, 7, false, true);
    CHECK(readQuestion(p.data(), (int)p.size(), q) && !strcmp(q.name, "x.y") && q.type == TYPE_AAAA && !q.rd && q.end == (int)p.size() - 11);
    p = ask("", 2);                                            // the root: a name with nothing in it
    CHECK(readQuestion(p.data(), (int)p.size(), q) && q.name[0] == 0);
    p = ask("a.b", TYPE_A);
    for (int cut = 0; cut < (int)p.size(); cut++) CHECK(!readQuestion(p.data(), cut, q));                     // every way to be cut short
    p = ask("a.b", TYPE_A); p[2] |= 0x80; CHECK(!readQuestion(p.data(), (int)p.size(), q));                    // an answer
    p = ask("a.b", TYPE_A); p[2] |= 0x28; CHECK(!readQuestion(p.data(), (int)p.size(), q));                    // another kind of request
    p = ask("a.b", TYPE_A); p[5] = 2; CHECK(!readQuestion(p.data(), (int)p.size(), q));
    p = ask("a.b", TYPE_A); p[5] = 0; CHECK(!readQuestion(p.data(), (int)p.size(), q));
    p = ask("a.b", TYPE_A); p[7] = 1; CHECK(!readQuestion(p.data(), (int)p.size(), q));
    p = ask("a.b", TYPE_A); p[12] = 0xC0; CHECK(!readQuestion(p.data(), (int)p.size(), q));                    // a short cut where a name should be
    p = ask("a.b", TYPE_A); p[12] = 64; CHECK(!readQuestion(p.data(), (int)p.size(), q));
    for (uint8_t odd : {(uint8_t)' ', (uint8_t)'<', (uint8_t)0, (uint8_t)0x80, (uint8_t)'.', (uint8_t)'/', (uint8_t)'"'}) {
      p = ask("a.b", TYPE_A); p[13] = odd;
      CHECK(!readQuestion(p.data(), (int)p.size(), q));
    }
    std::string longest;
    while (longest.size() < 253) longest += std::string(longest.empty() ? "" : ".") + std::string(std::min<size_t>(63, 253 - longest.size() - (longest.empty() ? 0 : 1)), 'k');
    CHECK(longest.size() == 253);
    p = ask(longest.c_str(), TYPE_A);
    CHECK(readQuestion(p.data(), (int)p.size(), q) && longest == q.name);
    p = ask((longest + ".x").c_str(), TYPE_A);
    CHECK(!readQuestion(p.data(), (int)p.size(), q));
    std::vector<uint8_t> huge(MAX_PACKET + 1, 0);
    CHECK(!readQuestion(huge.data(), (int)huge.size(), q));
  }

  // ---- the answer for a stopped name
  {
    Question q;
    uint8_t out[1600];
    for (bool edns : {false, true})
      for (bool rd : {false, true}) {
        auto p = ask("Ads.Example.com", TYPE_A, 0x0102, rd, edns);
        CHECK(readQuestion(p.data(), (int)p.size(), q));
        int n = stopReply(p.data(), q, false, out, sizeof out);
        Answer a = readAnswer(p, out, n);
        CHECK(a.ok && a.id == 0x0102 && a.qr && a.ra && a.rd == rd && a.rcode == 0 && a.answers == 1 && a.type == TYPE_A && a.klass == 1 && a.ttl == 60 && a.dataLen == 4 && a.zeros && a.sameQuestion);
        p = ask("ads.example.com", TYPE_AAAA, 9, rd, edns);
        readQuestion(p.data(), (int)p.size(), q);
        n = stopReply(p.data(), q, false, out, sizeof out);
        a = readAnswer(p, out, n);
        CHECK(a.ok && a.answers == 1 && a.type == TYPE_AAAA && a.dataLen == 16 && a.zeros && a.rcode == 0 && a.sameQuestion);
        for (uint16_t other : {(uint16_t)65, (uint16_t)64, (uint16_t)5, (uint16_t)16, (uint16_t)15, (uint16_t)255, (uint16_t)2}) {   // HTTPS, SVCB, CNAME, TXT, MX, ANY, NS
          p = ask("ads.example.com", other, 9, rd, edns);
          readQuestion(p.data(), (int)p.size(), q);
          n = stopReply(p.data(), q, false, out, sizeof out);
          a = readAnswer(p, out, n);
          CHECK(a.ok && a.answers == 0 && a.rcode == 0 && a.qr && a.sameQuestion && n == q.end);
        }
        p = ask("use-application-dns.net", TYPE_A, 9, rd, edns);
        readQuestion(p.data(), (int)p.size(), q);
        n = stopReply(p.data(), q, true, out, sizeof out);
        a = readAnswer(p, out, n);
        CHECK(a.ok && a.answers == 0 && a.rcode == 3 && a.sameQuestion);
      }
    auto p = ask("ads.example.com", TYPE_A, 9, true, false, 3);            // not the internet class: no address
    readQuestion(p.data(), (int)p.size(), q);
    CHECK(readAnswer(p, out, stopReply(p.data(), q, false, out, sizeof out)).answers == 0);
    p = ask("ads.example.com", TYPE_A);
    readQuestion(p.data(), (int)p.size(), q);
    CHECK(stopReply(p.data(), q, false, out, q.end + 15) == 0 && stopReply(p.data(), q, false, out, q.end + 16) == q.end + 16);
    p[3] = 0x30;                                                            // flags a device may set do not come back
    readQuestion(p.data(), (int)p.size(), q);
    stopReply(p.data(), q, false, out, sizeof out);
    CHECK(out[3] == 0x80);
  }

  // ---- a name and the names above it
  CHECK(underAny("doubleclick.net", "doubleclick.net") && underAny("ad.doubleclick.net", "doubleclick.net") && underAny("a.b.doubleclick.net", "x.y\ndoubleclick.net\nz.w"));
  CHECK(!underAny("notdoubleclick.net", "doubleclick.net") && !underAny("doubleclick.net.evil.com", "doubleclick.net") && !underAny("net", "doubleclick.net"));
  CHECK(!underAny("example.com", "ads.example.com") && underAny("x.ads.example.com", "ads.example.com"));
  CHECK(!underAny("a.b", "") && !underAny("a.b", "\n\n") && underAny("a.b", "\n a.b \r\n") && underAny("a.b", "c.d a.b"));
  CHECK(countNames("") == 0 && countNames("a.b") == 1 && countNames("a.b\nc.d\n") == 2 && countNames(SHORT_LIST) == 137);

  // ---- your own lists
  {
    char list[40] = "";
    CHECK(addName(list, sizeof list, "a.com") && !strcmp(list, "a.com"));
    CHECK(addName(list, sizeof list, "bb.com") && addName(list, sizeof list, "ccc.com") && !strcmp(list, "a.com\nbb.com\nccc.com"));
    CHECK(!addName(list, sizeof list, "bb.com") && !addName(list, sizeof list, ""));
    CHECK(lineOf(list, "bb.com") == list + 6 && !lineOf(list, "b.com") && !lineOf(list, "com") && !lineOf(list, "a.co"));
    CHECK(!addName(list, sizeof list, "this-one-is-too-long.example.com"));
    CHECK(addName(list, sizeof list, "dddd.com") && addName(list, sizeof list, "e.co"));           // 20 + 9 + 5 = 34 letters
    CHECK(strlen(list) == 34 && !addName(list, sizeof list, "f.org") && addName(list, sizeof list, "f.io") && strlen(list) == 39);
    CHECK(removeName(list, "bb.com") && !strcmp(list, "a.com\nccc.com\ndddd.com\ne.co\nf.io"));
    CHECK(removeName(list, "f.io") && !strcmp(list, "a.com\nccc.com\ndddd.com\ne.co"));
    CHECK(removeName(list, "a.com") && !strcmp(list, "ccc.com\ndddd.com\ne.co") && !removeName(list, "a.com"));
    CHECK(removeName(list, "dddd.com") && removeName(list, "ccc.com") && !strcmp(list, "e.co") && removeName(list, "e.co") && list[0] == 0);
    CHECK(!removeName(list, "e.co") && addName(list, sizeof list, "again.com"));
  }

  // ---- one line of a public list
  {
    std::vector<std::string> got;
    auto take = [&](const char *n) { got.push_back(n); };
    auto line = [&](const char *l) { got.clear(); return listLine(l, take); };
    CHECK(line("0.0.0.0 ads.example.com") == 1 && got[0] == "ads.example.com");
    CHECK(line("127.0.0.1\tAds.Example.com.  ") == 1 && got[0] == "ads.example.com");
    CHECK(line("0.0.0.0 a.example.com b.example.com # two on a line") == 2 && got[1] == "b.example.com");
    CHECK(line("ads.example.com") == 1 && line("  ads.example.com\r") == 1 && got[0] == "ads.example.com");
    CHECK(line("||ads.example.com^") == 1 && got[0] == "ads.example.com");
    CHECK(line(":: ads.example.com") == 1 && line("::1 localhost") == 0 && line("fe80::1%lo0 localhost") == 0);
    for (const char *nothing : {"", "   ", "# a comment", "#0.0.0.0 ads.example.com", "! a comment", "[Adblock Plus 2.0]", "127.0.0.1 localhost", "127.0.0.1 localhost.localdomain",
                                "255.255.255.255 broadcasthost", "0.0.0.0 0.0.0.0", "0.0.0.0 printer.local", "example.com##.banner", "example.com#@#.banner", "||ads.example.com^$third-party",
                                "@@||good.example.com^", "/banner/ads/*", "||ads.example.com/path^", "0.0.0.0 ads.example.com#no space", "ads.example.com,other.com", "http://ads.example.com/",
                                "0.0.0.0", "1.2.3.4 5.6.7.8", "|ads.example.com|", "*.ads.example.com"})
      CHECK(line(nothing) == 0);
    std::string tooLong = "0.0.0.0 " + std::string(300, 'a') + ".com ok.example.com";
    CHECK(line(tooLong.c_str()) == 1 && got[0] == "ok.example.com");
  }

  // ---- bytes into lines
  {
    std::string text;
    std::vector<std::string> want;
    for (int i = 0; i < 3000; i++) {
      std::string l = rnd() % 9 == 0 ? "" : "0.0.0.0 " + madeUp(i);
      if (rnd() % 50 == 0) l = std::string(401 + rnd() % 300, 'x');          // too long: dropped
      else if (!l.empty()) want.push_back(l);
      text += l + (rnd() % 3 ? "\n" : "\r\n");
    }
    text += "last.line.example";
    want.push_back("last.line.example");
    for (int round = 0; round < 4; round++) {
      Lines<> lines;
      std::vector<std::string> got;
      auto take = [&](const char *l) { got.push_back(l); };
      for (size_t at = 0; at < text.size();) {
        const size_t n = std::min<size_t>(text.size() - at, round == 0 ? 1 : 1 + rnd() % (round * 700));
        lines.feed((const uint8_t *)text.data() + at, (int)n, take);
        at += n;
      }
      lines.end(take);
      CHECK(got == want);
    }
  }

  // ---- the big list in flash, at the size it has on the board
  {
    const uint32_t BYTES = 0x160000;                                           // 1.4 MB, as on a 4 MB board
    Flash f(BYTES);
    BigList<Flash> big(f);
    CHECK(!big.begin() && !big.ready() && !big.has("a.b") && big.count() == 0);
    CHECK(big.room() == 134400);
    CHECK(big.add("a.b") == -1 && !big.finishLoad(1));                       // not without a start
    CHECK(big.startLoad() && big.busy());
    const uint32_t N = 92000;
    bool all = true;
    for (uint32_t i = 0; i < N; i++) all = all && big.add(madeUp(i).c_str()) == 1;
    CHECK(all && big.loaded() == N);
    all = true;
    for (uint32_t i = 0; i < N; i += 7) all = all && big.add(madeUp(i).c_str()) == 0;      // the same name twice counts once
    CHECK(all && big.loaded() == N && !big.ready() && !big.has(madeUp(5).c_str()));
    CHECK(big.finishLoad(1798000000u) && big.ready() && !big.busy() && big.count() == N && big.when() == 1798000000u);
    all = true;
    for (uint32_t i = 0; i < N; i++) all = all && big.has(madeUp(i).c_str());
    CHECK(all);
    uint32_t wrong = 0;
    for (uint32_t i = 0; i < 1000000; i++) wrong += big.has(madeUp(i, ".org").c_str()) ? 1 : 0;   // a million names that are not on it
    CHECK(wrong <= 1);
    printf("  big list: %u names, %u of 1,000,000 other names taken for a listed one\n", N, wrong);

    BigList<Flash> again(f);                                                  // the board starts again
    CHECK(again.begin() && again.count() == N && again.when() == 1798000000u && again.has(madeUp(77).c_str()) && !again.has("not.on.it"));

    // a second list goes into the other table; the first one works until the second is complete
    CHECK(again.startLoad());
    all = true;
    for (uint32_t i = 0; i < 50000; i++) all = all && again.add(madeUp(i, ".net").c_str()) == 1;
    CHECK(all && again.has(madeUp(77).c_str()) && !again.has(madeUp(77, ".net").c_str()) && again.count() == N);
    CHECK(again.finishLoad(1798600000u) && again.count() == 50000 && again.has(madeUp(77, ".net").c_str()) && !again.has(madeUp(77).c_str()));
    BigList<Flash> third(f);
    CHECK(third.begin() && third.count() == 50000 && third.when() == 1798600000u);
    CHECK(third.startLoad() && third.add("only.one.example") == 1 && third.finishLoad(0) && third.count() == 1 && third.has("only.one.example") && !third.has(madeUp(77, ".net").c_str()));
    BigList<Flash> fourth(f);
    CHECK(fourth.begin() && fourth.count() == 1 && fourth.when() == 0);
    // a load that is given up changes nothing
    CHECK(fourth.startLoad() && fourth.add("x.example") == 1);
    fourth.stopLoad();
    CHECK(!fourth.busy() && fourth.has("only.one.example") && !fourth.has("x.example") && !fourth.finishLoad(5));
    // an empty list never takes over
    CHECK(fourth.startLoad() && !fourth.finishLoad(5) && fourth.has("only.one.example"));
  }

  // ---- the power is cut somewhere during a load, at 400 different moments
  {
    const uint32_t BYTES = 16 * 4096;                                         // small, so every moment can be tried: two tables of 7,168 marks
    int oldKept = 0, newTaken = 0, bad = 0, firstLost = 0, firstMade = 0;
    for (int first = 0; first < 2; first++)                                   // first = 1: there is no older list to fall back on
      for (int cut = 0; cut < 200; cut++) {
        Flash f(BYTES);
        const uint32_t OLD = 900, NEW = 1200;
        if (!first) {
          BigList<Flash> b(f);
          b.begin(); b.startLoad();
          for (uint32_t i = 0; i < OLD; i++) b.add(madeUp(i).c_str());
          if (!b.finishLoad(111)) bad++;
        }
        BigList<Flash> b(f);
        b.begin();
        f.ops = 0;
        f.cutAt = cut < 120 ? cut * 11 : 8 + NEW + 6 - (cut - 120) % 14 + (cut - 120) / 14;    // spread out, then thick around the last writes
        b.startLoad();
        for (uint32_t i = 0; i < NEW; i++) b.add(madeUp(i, ".net").c_str());
        b.finishLoad(222);
        f.cutAt = -1; f.dead = false; f.cutNow = false;                       // the power comes back
        BigList<Flash> after(f);
        const bool have = after.begin();
        bool oldAll = true, newAll = true, oldAny = false, newAny = false;
        for (uint32_t i = 0; i < OLD; i++) { const bool h = after.has(madeUp(i).c_str()); oldAll = oldAll && h; oldAny = oldAny || h; }
        for (uint32_t i = 0; i < NEW; i++) { const bool h = after.has(madeUp(i, ".net").c_str()); newAll = newAll && h; newAny = newAny || h; }
        if (have && after.count() == NEW && after.when() == 222 && newAll && !oldAny) (first ? firstMade : newTaken)++;
        else if (!first && have && after.count() == OLD && after.when() == 111 && oldAll && !newAny) oldKept++;
        else if (first && !have && !oldAny && !newAny) firstLost++;
        else bad++;
        // and the next load on the same flash works
        BigList<Flash> next(f);
        next.begin();
        if (!(next.startLoad() && next.add("fresh.example") == 1 && next.finishLoad(333) && next.has("fresh.example") && next.count() == 1)) bad++;
      }
    CHECK(bad == 0);
    CHECK(oldKept > 100 && newTaken > 10 && oldKept + newTaken == 200);
    CHECK(firstLost > 100 && firstMade > 10 && firstLost + firstMade == 200);
    printf("  power cuts: old list kept %d times, new list complete %d times; with no old list: none %d times, complete %d times\n", oldKept, newTaken, firstLost, firstMade);
  }

  // ---- a table that is full, a flash that is too small, a flash that is broken, a flash full of rubbish
  {
    Flash f(16 * 4096);
    BigList<Flash> b(f);
    b.begin();
    CHECK(b.room() == 5376 && b.startLoad());
    int added = 0;
    for (uint32_t i = 0; i < 6000; i++) added += b.add(madeUp(i).c_str()) == 1 ? 1 : 0;
    CHECK(added == 5376 && b.add("one.more.example") == -1 && b.finishLoad(1) && b.count() == 5376);
    bool all = true;
    for (uint32_t i = 0; i < 5376; i++) all = all && b.has(madeUp(i).c_str());
    CHECK(all && !b.has(madeUp(5376).c_str()));

    Flash tiny(4096);
    BigList<Flash> t(tiny);
    CHECK(!t.begin() && !t.startLoad() && t.add("a.b") == -1 && !t.has("a.b"));

    Flash broken(16 * 4096);
    broken.broken = true;
    BigList<Flash> k(broken);
    CHECK(!k.begin() && !k.startLoad() && !k.busy());
    broken.broken = false;
    CHECK(k.startLoad());
    broken.broken = true;
    CHECK(k.add("a.b") == -1 && !k.finishLoad(1) && !k.ready());

    Flash rubbish(16 * 4096);
    for (auto &byte : rubbish.mem) byte = (uint8_t)rnd();
    BigList<Flash> r(rubbish);
    CHECK(!r.begin() && !r.has("a.b"));
    CHECK(r.startLoad() && r.add("a.b") == 1 && r.finishLoad(9) && r.has("a.b") && r.count() == 1);
  }

  // ---- which answer a name gets
  {
    NoBig none;
    SetBig big;
    big.in.insert("listed.example.com");
    CHECK(decide("", "", "", SHORT_LIST, none, false, true) == PASSED);
    CHECK(decide("ad.doubleclick.net", "", "", SHORT_LIST, none, false, true) == STOPPED_SHORT);
    CHECK(decide("ad.doubleclick.net", "doubleclick.net", "", SHORT_LIST, none, false, true) == ALLOWED_BY_YOU);
    CHECK(decide("ad.doubleclick.net", "", "", SHORT_LIST, none, true, true) == PASSED);                      // paused
    CHECK(decide("my.site", "", "x.y\nmy.site", SHORT_LIST, none, false, true) == STOPPED_BY_YOU && decide("a.my.site", "a.my.site", "my.site", SHORT_LIST, none, false, true) == ALLOWED_BY_YOU);
    CHECK(decide("listed.example.com", "", "", SHORT_LIST, big, false, true) == STOPPED_BIG && decide("x.listed.example.com", "", "", SHORT_LIST, big, false, true) == PASSED);
    CHECK(decide("listed.example.com", "example.com", "", SHORT_LIST, big, false, true) == ALLOWED_BY_YOU);
    for (const char *n : {"use-application-dns.net", "mask.icloud.com", "mask-h2.icloud.com"}) {
      CHECK(decide(n, "", "", SHORT_LIST, none, false, true) == NO_SUCH_NAME && decide(n, "", "", SHORT_LIST, none, true, true) == NO_SUCH_NAME);
      CHECK(decide(n, "", "", SHORT_LIST, none, false, false) == PASSED);
    }
    CHECK(decide("icloud.com", "", "", SHORT_LIST, none, false, true) == PASSED && decide("www.icloud.com", "", "", SHORT_LIST, none, false, true) == PASSED);
    CHECK(stops(STOPPED_BIG) && stops(STOPPED_SHORT) && stops(STOPPED_BY_YOU) && stops(NO_SUCH_NAME) && !stops(PASSED) && !stops(ALLOWED_BY_YOU));

    // the short list: every name is a tidy name, none twice, and it lets the sites through that people use
    std::set<std::string> seen;
    std::string all = SHORT_LIST;
    for (size_t at = 0; at < all.size();) {
      const size_t e = all.find('\n', at);
      const std::string one = all.substr(at, e == std::string::npos ? std::string::npos : e - at);
      CHECK(tidy(one.c_str(), name) == (int)one.size() && one == name && worthListing(name) && seen.insert(one).second);
      at = e == std::string::npos ? all.size() : e + 1;
    }
    CHECK(seen.size() == 137);
    for (const char *good : {"google.com", "www.google.com", "mail.google.com", "accounts.google.com", "play.google.com", "maps.google.com", "fonts.googleapis.com", "ajax.googleapis.com",
                             "www.gstatic.com", "youtube.com", "www.youtube.com", "i.ytimg.com", "facebook.com", "www.facebook.com", "graph.facebook.com", "connect.facebook.net",
                             "static.xx.fbcdn.net", "whatsapp.com", "web.whatsapp.com", "instagram.com", "messenger.com", "wikipedia.org", "en.wikipedia.org", "github.com",
                             "microsoft.com", "login.microsoftonline.com", "bing.com", "www.bing.com", "apple.com", "icloud.com", "amazon.com", "www.amazon.com", "netflix.com", "zoom.us",
                             "yahoo.com", "mail.yahoo.com", "linkedin.com", "www.linkedin.com", "pinterest.com", "www.pinterest.com", "snapchat.com", "tiktok.com", "www.tiktok.com",
                             "twitter.com", "x.com", "yandex.ru", "xiaomi.com", "samsung.com", "unity3d.com", "unity.com", "statcounter.com", "mixpanel.com", "segment.com", "oppo.com",
                             "prothomalo.com", "www.daraz.com.bd", "bkash.com", "pool.ntp.org", "raw.githubusercontent.com", "tanzir71.github.io"})
      CHECK(decide(good, "", "", SHORT_LIST, none, false, true) == PASSED);
    for (const char *ad : {"doubleclick.net", "stats.g.doubleclick.net", "securepubads.g.doubleclick.net", "pagead2.googlesyndication.com", "www.google-analytics.com", "ssl.google-analytics.com",
                           "www.googletagmanager.com", "adservice.google.com", "an.facebook.com", "unityads.unity3d.com", "config.unityads.unity3d.com", "c.statcounter.com", "cdn.mxpnl.com",
                           "api.segment.io", "ib.adnxs.com", "static.criteo.net", "cdn.taboola.com", "widgets.outbrain.com", "bat.bing.com", "px.ads.linkedin.com", "mc.yandex.ru",
                           "api.ad.xiaomi.com", "config.samsungads.com", "aax.amazon-adsystem.com", "b.scorecardresearch.com"})
      CHECK(decide(ad, "", "", SHORT_LIST, none, false, true) == STOPPED_SHORT);
  }

  // ---- who asked: the waiting list
  {
    Pending<4> p;
    Waiting w;
    CHECK(p.add(0x0A000001, 5000, 0x1111, 1, 0, 1000) && p.add(0x0A000002, 5001, 0x2222, 2, 1, 1001) && p.waiting() == 2);
    CHECK(!p.add(0x0A000003, 5002, 0x3333, 2, 0, 1002));                     // that number is taken
    CHECK(!p.take(2, 0, w) && !p.take(3, 1, w) && p.waiting() == 2);         // the wrong service, the wrong number
    CHECK(p.take(2, 1, w) && w.ip == 0x0A000002 && w.port == 5001 && w.theirs == 0x2222 && !p.take(2, 1, w));
    CHECK(p.add(1, 1, 1, 10, 0, 1010) && p.add(1, 1, 1, 11, 0, 1011) && p.add(1, 1, 1, 12, 0, 1012) && p.waiting() == 4 && p.dropped == 0);
    CHECK(p.add(1, 1, 1, 13, 0, 1013) && p.waiting() == 4 && p.dropped == 1 && !p.inUse(1) && p.inUse(13));       // full: the oldest made way
    int lost[2] = {0, 0};
    CHECK(p.expire(5010, 4000, [&](uint8_t via) { lost[via]++; }) == 1 && lost[0] == 1 && p.waiting() == 3);
    CHECK(p.expire(9000, 4000, [&](uint8_t via) { lost[via]++; }) == 3 && p.waiting() == 0);
    Pending<4> wrap;                                                          // the clock of the board starts again at zero after 49 days
    CHECK(wrap.add(1, 1, 1, 1, 0, 0xFFFFFF00u) && wrap.expire(0x00000100u, 4000, [&](uint8_t) {}) == 0 && wrap.expire(0x00001000u, 4000, [&](uint8_t) {}) == 1);

    Choice c;
    c.lost(0); c.lost(0); CHECK(c.now == 0);
    c.answered(0); c.lost(0); c.lost(0); CHECK(c.now == 0);
    c.lost(1); c.lost(1); c.lost(1); CHECK(c.now == 0);                      // the other one being silent does not matter
    c.lost(0); CHECK(c.now == 1);
    c.lost(1); c.lost(1); c.lost(1); CHECK(c.now == 0);
  }

  // ---- the counts and the last names
  {
    Counts c;
    c.note(false); c.note(true); c.note(true);
    CHECK(c.asked == 3 && c.stopped == 2 && c.askedIn(23) == 3 && c.stoppedIn(23) == 2 && c.askedIn(22) == 0 && c.dayAsked() == 3);
    c.roll(1); c.note(false);
    CHECK(c.askedIn(23) == 1 && c.askedIn(22) == 3 && c.stoppedIn(22) == 2 && c.dayAsked() == 4 && c.dayStopped() == 2);
    c.roll(23);
    CHECK(c.askedIn(0) == 3 && c.askedIn(1) == 1 && c.askedIn(23) == 0);
    c.roll(24);
    CHECK(c.askedIn(0) == 1 && c.dayAsked() == 1 && c.asked == 4);
    c.roll(1000); CHECK(c.dayAsked() == 0 && c.asked == 4 && c.hour == 1000);
    for (int i = 0; i < 70000; i++) c.note(true);
    CHECK(c.askedIn(23) == 65535 && c.stoppedIn(23) == 65535 && c.asked == 70004);

    Recent<5, 12> r;
    r.add("a.example", 0); r.add("b.example", 4); r.add("a.example", 0);
    CHECK(r.size() == 2 && !strcmp(r.at(0), "b.example") && r.why(0) == 4 && !strcmp(r.at(1), "a.example") && r.complete(0));
    r.add("a-very-long-name.example", 3);
    CHECK(r.size() == 3 && !strcmp(r.at(0), "a-very-long") && !r.complete(0) && r.complete(1));
    for (int i = 0; i < 20; i++) { char n[12]; snprintf(n, sizeof n, "n%d.ex", i); r.add(n, 0); }
    CHECK(r.size() == 5 && !strcmp(r.at(0), "n19.ex") && !strcmp(r.at(4), "n15.ex"));
    r.clear(); CHECK(r.size() == 0);
  }

  // ---- the whole job: packets in, packets out
  {
    Net net;
    SetBig big;
    big.in.insert("tracker.example.com");
    Server<Net, SetBig, 8> s(net, big);
    s.shortList = SHORT_LIST;
    auto dev = [&](std::vector<uint8_t> p, uint32_t ip, uint16_t port, uint32_t now) { s.fromDevice(p.data(), (int)p.size(), ip, port, now); };
    auto svc = [&](std::vector<uint8_t> p, uint8_t via) { s.fromService(p.data(), (int)p.size(), via); };
    auto answerTo = [&](const std::vector<uint8_t> &q) { std::vector<uint8_t> a = q; a[2] |= 0x80; a[3] |= 0x80; a.push_back(0xAB); return a; };

    // a stopped name is answered at once, and nothing leaves the home
    auto q1 = ask("ad.doubleclick.net", TYPE_A, 0x4242);
    dev(q1, 0xC0A80005, 40000, 10);
    CHECK(net.out.size() == 1 && net.out[0].device && net.out[0].ip == 0xC0A80005 && net.out[0].port == 40000);
    Answer a = readAnswer(q1, net.out[0].data.data(), (int)net.out[0].data.size());
    CHECK(a.ok && a.id == 0x4242 && a.answers == 1 && a.zeros && s.pending.waiting() == 0 && s.counts.asked == 1 && s.counts.stopped == 1);
    CHECK(s.lastStopped.size() == 1 && !strcmp(s.lastStopped.at(0), "ad.doubleclick.net") && s.lastStopped.why(0) == STOPPED_SHORT && s.lastPassed.size() == 0);
    net.out.clear();
    dev(ask("tracker.example.com", TYPE_AAAA, 1), 0xC0A80005, 40001, 11);
    CHECK(net.out.size() == 1 && net.out[0].device && s.lastStopped.why(0) == STOPPED_BIG);
    net.out.clear();

    // another name goes to the DNS service under a new number, and the answer comes back under the old one
    auto q2 = ask("Example.org", TYPE_A, 0x7777);
    dev(q2, 0xC0A80006, 41000, 20);
    CHECK(net.out.size() == 1 && !net.out[0].device && net.out[0].via == 0 && net.out[0].data.size() == q2.size());
    CHECK(net.out[0].data[0] == 0 && net.out[0].data[1] == 100 && memcmp(net.out[0].data.data() + 2, q2.data() + 2, q2.size() - 2) == 0);
    CHECK(s.pending.waiting() == 1 && s.lastPassed.size() == 1 && !strcmp(s.lastPassed.at(0), "example.org"));
    auto r2 = answerTo(net.out[0].data);
    net.out.clear();
    svc(r2, 1);                                                               // from the service that was not asked: dropped
    CHECK(net.out.empty() && s.pending.waiting() == 1);
    auto forged = r2; forged[1] = 101;
    svc(forged, 0);                                                           // a number nobody waits for: dropped
    CHECK(net.out.empty());
    auto notAnswer = r2; notAnswer[2] &= 0x7F;
    svc(notAnswer, 0);                                                        // a question from the service side: dropped
    CHECK(net.out.empty());
    svc(r2, 0);
    CHECK(net.out.size() == 1 && net.out[0].device && net.out[0].ip == 0xC0A80006 && net.out[0].port == 41000 && net.out[0].data[0] == 0x77 && net.out[0].data[1] == 0x77);
    CHECK(net.out[0].data.size() == r2.size() && net.out[0].data.back() == 0xAB && s.pending.waiting() == 0);
    net.out.clear();
    svc(r2, 0);                                                               // the same answer a second time: dropped
    CHECK(net.out.empty());

    // two devices that use the same number do not get each other's answers
    dev(ask("one.example", TYPE_A, 0x0001), 0xC0A80010, 50000, 30);
    dev(ask("two.example", TYPE_A, 0x0001), 0xC0A80011, 50000, 30);
    CHECK(net.out.size() == 2 && net.out[0].data[1] != net.out[1].data[1]);
    auto first = answerTo(net.out[0].data), second = answerTo(net.out[1].data);
    net.out.clear();
    svc(second, 0); svc(first, 0);
    CHECK(net.out.size() == 2 && net.out[0].ip == 0xC0A80011 && net.out[1].ip == 0xC0A80010 && strstr((const char *)net.out[0].data.data() + 13, "two") && strstr((const char *)net.out[1].data.data() + 13, "one"));
    net.out.clear();

    // a packet it cannot read is passed on as it is, and its name is not kept
    auto odd = ask("a.b", TYPE_A, 0x0909); odd[13] = '<';
    const int kept = s.lastPassed.size();
    dev(odd, 0xC0A80012, 50001, 40);
    CHECK(net.out.size() == 1 && !net.out[0].device && s.unread == 1 && s.lastPassed.size() == kept && net.out[0].data[13] == '<');
    net.out.clear();
    std::vector<uint8_t> shortOne(11, 0), answerIn = ask("a.b", TYPE_A); answerIn[2] |= 0x80;
    dev(shortOne, 1, 1, 41); dev(answerIn, 1, 1, 41);
    CHECK(net.out.empty());

    // your lists, the pause, and names not kept
    s.allowed = "doubleclick.net"; s.stopped = "example.org";
    dev(ask("ad.doubleclick.net", TYPE_A), 1, 1, 50); CHECK(net.out.size() == 1 && !net.out[0].device && s.lastPassed.why(0) == ALLOWED_BY_YOU);
    net.out.clear();
    dev(ask("www.example.org", TYPE_A), 1, 1, 50); CHECK(net.out.size() == 1 && net.out[0].device && s.lastStopped.why(0) == STOPPED_BY_YOU);
    net.out.clear();
    s.paused = true;
    dev(ask("www.example.org", TYPE_A), 1, 1, 51); CHECK(net.out.size() == 1 && !net.out[0].device);
    net.out.clear();
    dev(ask("use-application-dns.net", TYPE_A), 1, 1, 51);
    CHECK(net.out.size() == 1 && net.out[0].device && (net.out[0].data[3] & 15) == 3);
    net.out.clear();
    s.paused = false; s.keepNames = false;
    const int before = s.lastStopped.size();
    dev(ask("secret.doubleclick.com.example.org", TYPE_A), 1, 1, 52);
    CHECK(net.out.size() == 1 && net.out[0].device && s.lastStopped.size() == before);
    net.out.clear();

    // a DNS service that says nothing: after three lost questions the other one is asked.
    // Two questions from above are still waiting; this is the third. The packet it could not read does not count.
    dev(ask("silent.example", TYPE_A), 1, 1, 55);
    net.out.clear();
    s.tick(60);
    const uint32_t gone = s.unanswered;                                      // the ones left over from above
    CHECK(s.pending.waiting() > 0);
    s.tick(5000);
    CHECK(s.pending.waiting() == 0 && s.unanswered > gone && s.choice.now == 1);
    dev(ask("after.example", TYPE_A), 1, 1, 6000);
    CHECK(net.out.size() == 1 && !net.out[0].device && net.out[0].via == 1);
    auto late = answerTo(net.out[0].data);
    net.out.clear();
    svc(late, 0);                                                             // right number, wrong service
    CHECK(net.out.empty());
    svc(late, 1);
    CHECK(net.out.size() == 1 && s.choice.now == 1);
    net.out.clear();

    // more questions than it can hold: the oldest are let go, nothing breaks
    for (int i = 0; i < 40; i++) dev(ask(madeUp(i, ".com").c_str(), TYPE_A, (uint16_t)i), 0xC0A80100 + i, 1000, 7000 + i);
    CHECK(net.out.size() == 40 && s.pending.waiting() == 8 && s.pending.dropped == 32);
    net.out.clear();
    net.stuck = true;                                                         // a dice that always gives the same number
    dev(ask("stuck.example", TYPE_A), 1, 1, 8000);
    dev(ask("stuck2.example", TYPE_A), 1, 1, 8000);
    CHECK(net.out.size() <= 1);
  }

  // ---- 300,000 packets of rubbish and of damaged questions: nothing crashes, and no odd letter gets into a name
  {
    Net net;
    NoBig none;
    Server<Net, NoBig> s(net, none);
    s.shortList = SHORT_LIST;
    Question q;
    uint8_t out[1600];
    bool clean = true;
    int read = 0;
    for (int round = 0; round < 300000; round++) {
      std::vector<uint8_t> p;
      if (round % 3 == 0) {
        p.resize(rnd() % 80);
        for (auto &b : p) b = (uint8_t)rnd();
      } else {
        p = ask(madeUp(round, round % 2 ? ".doubleclick.net" : ".com").c_str(), (uint16_t)(rnd() % 70), (uint16_t)rnd(), rnd() % 2, rnd() % 2);
        for (int hits = rnd() % 4; hits > 0; hits--) p[rnd() % p.size()] = (uint8_t)rnd();
        if (rnd() % 5 == 0) p.resize(rnd() % (p.size() + 1));
      }
      if (readQuestion(p.data(), (int)p.size(), q)) {
        read++;
        for (const char *c = q.name; *c; c++) clean = clean && (nameChar(*c) || *c == '.');
        clean = clean && strlen(q.name) <= MAX_NAME && q.end <= (int)p.size();
        const int n = stopReply(p.data(), q, round % 7 == 0, out, sizeof out);
        clean = clean && n >= q.end && n <= q.end + 28;
      }
      net.out.clear();
      s.fromDevice(p.data(), (int)p.size(), rnd(), (uint16_t)rnd(), round);
      if (!net.out.empty()) s.fromService(net.out[0].data.data(), (int)net.out[0].data.size(), rnd() % 2);
      clean = clean && net.out.size() <= 2;
      if (round % 1000 == 0) s.tick(round);
    }
    CHECK(clean && read > 50000);
  }

  // ---- rubbish that no service answers does not make us leave a service that works
  {
    Pending<8> p;
    int lost = 0;
    CHECK(p.add(1, 1, 1, 1, 0, 100, false) && p.add(1, 1, 1, 2, 0, 100, false) && p.add(1, 1, 1, 3, 0, 100, false) && p.add(1, 1, 1, 4, 0, 100));
    CHECK(p.expire(5000, 4000, [&](uint8_t) { lost++; }) == 4 && lost == 1 && p.waiting() == 0);
    Flash f(64 * 1024);
    BigList<Flash> none(f);
    none.begin();
    Net net;
    Server<Net, BigList<Flash>, 16> s(net, none);
    for (int i = 0; i < 12; i++) {
      uint8_t junk[20] = {(uint8_t)i, 7, 0x28, 0, 0, 1, 0, 0, 0, 0, 0, 0, 3, 'a', 'b', 'c', 0, 0, 6, 0};     // not the ordinary kind of question
      s.fromDevice(junk, sizeof junk, 9, 9, 100 + i);
    }
    CHECK(s.unread == 12 && s.pending.waiting() == 12 && net.out.size() == 12);
    s.tick(6000);
    CHECK(s.pending.waiting() == 0 && s.unanswered == 12 && s.choice.now == 0);       // still the first service
  }

  // ---- a device that says it can take 4096 bytes is passed on as one that takes 1232
  {
    Flash f(64 * 1024);
    BigList<Flash> none(f);
    none.begin();
    Net net;
    Server<Net, BigList<Flash>, 16> s(net, none);
    auto withNote = [&](int size) {
      auto p = ask("big.example.org", TYPE_A, 0x7777);
      p[11] = 1;                                                // one extra record: the note about sizes
      const uint8_t note[11] = {0, 0, 41, (uint8_t)(size >> 8), (uint8_t)size, 0, 0, 0x80, 0, 0, 0};
      p.insert(p.end(), note, note + 11);
      return p;
    };
    for (int size : {4096, 1400, 1233, 65535}) {
      net.out.clear();
      s.fromDevice(withNote(size).data(), (int)withNote(size).size(), 5, 5, 10);
      const auto &d = net.out[0].data;
      CHECK(net.out.size() == 1 && !net.out[0].device && d.size() == withNote(size).size() && (d[d.size() - 8] << 8 | d[d.size() - 7]) == 1232 && d[d.size() - 4] == 0x80);
    }
    for (int size : {1232, 512, 0}) {                           // smaller ones stay as they are
      net.out.clear();
      s.fromDevice(withNote(size).data(), (int)withNote(size).size(), 5, 5, 10);
      const auto &d = net.out[0].data;
      CHECK(net.out.size() == 1 && (d[d.size() - 8] << 8 | d[d.size() - 7]) == size);
    }
    net.out.clear();                                            // a question with no note is not touched past its number
    auto plain = ask("big.example.org", TYPE_A, 0x7777), sent = plain;
    s.fromDevice(sent.data(), (int)sent.size(), 5, 5, 10);
    CHECK(net.out.size() == 1 && std::equal(plain.begin() + 2, plain.end(), net.out[0].data.begin() + 2));
    Question q;
    auto cut = withNote(4096);
    CHECK(readQuestion(cut.data(), (int)cut.size() - 1, q) && !fitAnswer(cut.data(), (int)cut.size() - 1, q));   // a note that is cut short
    auto other = withNote(4096); other[q.end + 2] = 16;                                                          // another kind of record
    CHECK(!fitAnswer(other.data(), (int)other.size(), q));
  }

  // ---- an answer that comes in pieces
  {
    const std::string body = "0.0.0.0 ads.example.com\n0.0.0.0 track.example.net\n# a note\n";
    auto pieces = [&](std::initializer_list<int> sizes) {
      std::string out;
      size_t at = 0;
      char head[32];
      for (int n : sizes) {
        const int take = (int)std::min(body.size() - at, (size_t)n);
        snprintf(head, sizeof head, at % 2 ? "%x;name=value\r\n" : "%X\r\n", take);
        out += head;
        out += body.substr(at, take);
        out += "\r\n";
        at += take;
      }
      out += "0\r\nSome-Trailer: x\r\n\r\n";
      return out;
    };
    const std::string wire = pieces({1, 9, 20, 500});
    for (int step : {1, 2, 3, 7, 4096}) {                      // however the network cuts it up, the same body comes out
      Unchunk u;
      std::string got;
      bool ok = true;
      for (size_t at = 0; at < wire.size(); at += step)
        ok = ok && u.feed((const uint8_t *)wire.data() + at, (int)std::min(wire.size() - at, (size_t)step), [&](const uint8_t *d, int n) { got.append((const char *)d, n); });
      CHECK(ok && u.done() && got == body);
    }
    for (const char *bad : {"zz\r\nab\r\n", "5\r\nabcdeX\r\n0\r\n\r\n", "\r\n", "5\nabcde", "12345678\r\n", "-1\r\n"}) {
      Unchunk u;
      std::string got;
      CHECK(!u.feed((const uint8_t *)bad, (int)strlen(bad), [&](const uint8_t *d, int n) { got.append((const char *)d, n); }) && !u.done());
    }
    Unchunk half;
    std::string got;
    CHECK(half.feed((const uint8_t *)"5\r\nabc", 6, [&](const uint8_t *d, int n) { got.append((const char *)d, n); }) && !half.done() && got == "abc");
    int names = 0;                                              // and the list reader gets whole lines out of it
    Unchunk u;
    Lines<> lines;
    u.feed((const uint8_t *)wire.data(), (int)wire.size(), [&](const uint8_t *d, int n) {
      lines.feed(d, n, [&](const char *l) { names += listLine(l, [](const char *) {}); });
    });
    CHECK(names == 2);
  }

  // ---- the address of a DNS service, as typed on the page
  {
    uint8_t ip[4], self[4] = {192, 168, 0, 50};
    CHECK(readIp("9.9.9.9", ip) && ip[0] == 9 && ip[3] == 9);
    CHECK(readIp("192.168.0.1", ip) && ip[0] == 192 && ip[1] == 168 && ip[2] == 0 && ip[3] == 1);
    CHECK(readIp("255.255.255.255", ip) && readIp("0.0.0.0", ip) && readIp("001.002.003.004", ip) && ip[3] == 4);
    for (const char *bad : {"", "1.1.1", "1.1.1.1.1", "1.1.1.", ".1.1.1", "1..1.1", "256.1.1.1", "1.1.1.1 ", " 1.1.1.1", "1.1.1.1\n", "one.one.one.one", "1.1.1.-1", "1,1,1,1", "0x1.1.1.1", "1111.1.1.1", "dns.google", "2606:4700::1111"})
      CHECK(!readIp(bad, ip));
    for (const char *good : {"1.1.1.1", "9.9.9.9", "192.168.0.1", "10.0.0.1", "223.255.255.1"})
      CHECK(readIp(good, ip) && usableService(ip, self));
    for (const char *bad : {"0.0.0.0", "0.1.2.3", "127.0.0.1", "224.0.0.251", "239.255.255.250", "255.255.255.255", "192.168.0.50"})
      CHECK(readIp(bad, ip) && !usableService(ip, self));
  }

  if (failed) { printf("block: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("block: all %d checks passed\n", checks);
  return 0;
}
