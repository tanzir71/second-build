// Checks of the rules of Wire Scope on a computer:  g++ -std=c++17 test_scope.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/wire_scope/scope_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 3;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace scope;

static uint32_t T[MAX_CHANGES];
static uint8_t V[MAX_CHANGES];
static Capture fresh(uint32_t rate, uint8_t mask, uint8_t levels) { Capture c; c.t = T; c.v = V; c.begin(rate, mask, levels); return c; }

// Samples a made-up signal the slow, plain way: one level for every sample.
template <typename F> static Capture record(uint32_t rate, uint32_t samples, F level) {
  Capture c = fresh(rate, 0xFF, level(0));
  for (uint32_t i = 1; i < samples; i++)
    if (!c.sample(i, level(i))) break;
  return c;
}

// The level of a serial wire at a time in seconds, for a text sent at a speed, starting at "from" seconds.
static bool serialLevel(const std::string &text, double baud, double from, double time) {
  const double bitTime = 1.0 / baud;
  const double into = time - from;
  if (into < 0) return true;
  const long bitNo = (long)(into / bitTime);
  const size_t byteNo = (size_t)(bitNo / 10);
  if (byteNo >= text.size()) return true;
  const int k = (int)(bitNo % 10);
  if (k == 0) return false;                    // start bit
  if (k == 9) return true;                     // stop bit
  return ((unsigned char)text[byteNo] >> (k - 1)) & 1;
}

int main() {
  // rates and lengths
  CHECK(rateOk(1000000) && rateOk(1000) && rateOk(200000) && !rateOk(0) && !rateOk(123456) && !rateOk(2000000));
  CHECK(longestMs(1000000) == 200 && longestMs(200000) == 200 && longestMs(100000) == 10000 && longestMs(1000) == 10000);
  CHECK(samplesFor(1000000, 200) == 200000 && samplesFor(100000, 10000) == 1000000 && samplesFor(1000, 1) == 1);
  for (uint32_t r : RATES) CHECK(1000000 % r == 0);                                  // every rate is a whole number of millionths of a second

  // the eight pins out of the chip's word, each alone and all together
  for (int ch = 0; ch < CHANNELS; ch++) CHECK(pack(1u << GPIO_OF[ch]) == (1 << ch));
  CHECK(pack(0xFFFFFFFF) == 0xFF && pack(0) == 0);
  CHECK(pack(~((1u << 16) | (1u << 17) | (1u << 18) | (1u << 19) | (1u << 21) | (1u << 22) | (1u << 23) | (1u << 4))) == 0);   // no other pin leaks in
  for (int i = 0; i < 2000; i++) {
    const uint32_t in = rnd() << 8 | (rnd() & 0xFF);
    uint8_t want = 0;
    for (int ch = 0; ch < CHANNELS; ch++) if (in & (1u << GPIO_OF[ch])) want |= (uint8_t)(1 << ch);
    if (pack(in) != want) { CHECK(false); break; }
  }
  checks++;

  // a capture keeps only the changes
  {
    Capture c = fresh(1000, 0xFF, 0x01);
    CHECK(c.sample(1, 0x01) && c.sample(2, 0x01) && c.count == 0 && c.samples == 3);
    CHECK(c.sample(3, 0x03) && c.sample(4, 0x03) && c.sample(5, 0x02) && c.count == 2 && c.samples == 6);
    CHECK(c.at(0) == 0x01 && c.at(2) == 0x01 && c.at(3) == 0x03 && c.at(4) == 0x03 && c.at(5) == 0x02 && c.at(99) == 0x02);
    CHECK(T[0] == 3 && V[0] == 0x03 && T[1] == 5 && V[1] == 0x02);
  }
  {
    Capture c = fresh(1000, 0xFF, 0);                                              // a wire that changes at every sample fills the room
    uint32_t i = 1;
    while (c.sample(i, i & 1)) i++;
    CHECK(c.full && c.count == MAX_CHANGES && i == MAX_CHANGES + 1 && c.samples == MAX_CHANGES + 1 && c.at(MAX_CHANGES) == (MAX_CHANGES & 1));
  }
  // "at" agrees with the plain row of samples, for random signals
  for (int round = 0; round < 20; round++) {
    std::vector<uint8_t> row(5000);
    uint8_t level = (uint8_t)rnd();
    for (auto &x : row) { if (rnd() % 7 == 0) level ^= (uint8_t)(1 << (rnd() % 8)); x = level; }
    Capture c = record(100000, (uint32_t)row.size(), [&](uint32_t i) { return row[i]; });
    bool same = c.samples == row.size();
    for (uint32_t i = 0; i < row.size() && same; i++) same = c.at(i) == row[i];
    CHECK(same);
  }

  // measuring: a square wave of 1,000 a second, a quarter of the time high, on channel 3
  {
    Capture c = record(100000, 10000, [](uint32_t i) { return (uint8_t)((i % 100) < 25 ? 0x04 : 0); });
    const Stats s = measure(c, 2);
    CHECK(s.rises == 99 && s.falls == 100 && s.high == 2500 && s.hz100(c.rate) == 100000 && s.even() && s.shortest == 100 && s.longest == 100);
    const Stats quiet = measure(c, 0);
    CHECK(quiet.rises == 0 && quiet.falls == 0 && quiet.high == 0 && quiet.hz100(c.rate) == 0);
    Capture high = record(1000, 500, [](uint32_t) { return (uint8_t)0x80; });
    CHECK(measure(high, 7).high == 500 && measure(high, 7).rises == 0);
    Capture once = record(1000, 500, [](uint32_t i) { return (uint8_t)(i >= 100 ? 1 : 0); });
    CHECK(measure(once, 0).rises == 1 && measure(once, 0).hz100(1000) == 0 && measure(once, 0).high == 400 && !measure(once, 0).even());
  }
  // 50 a second, measured at the slowest rate
  {
    Capture c = record(1000, 2000, [](uint32_t i) { return (uint8_t)((i % 20) < 10 ? 2 : 0); });
    CHECK(measure(c, 1).hz100(c.rate) == 5000 && measure(c, 1).high == 1000 && measure(c, 1).even());
    // a clock that is one sample early or late now and then still counts as even. One that skips a beat does not
    Capture jitter = record(100000, 5000, [](uint32_t i) { return (uint8_t)(((i + (i / 700) % 2) % 50) < 25 ? 1 : 0); });
    CHECK(measure(jitter, 0).even());
    Capture skips = record(100000, 5000, [](uint32_t i) { return (uint8_t)((i % 50) < 25 && (i / 50) % 9 != 4 ? 1 : 0); });
    CHECK(!measure(skips, 0).even());
  }

  // serial text: every usual speed, at rates from just enough to plenty
  {
    uint8_t out[400];
    uint32_t bad = 0, cut = 0;
    const std::string text = "Hello, Wire Scope! \x00\xFF\x55\xAA 0123456789";
    const std::string full(text.c_str(), 40);
    for (uint32_t baud : {300u, 1200u, 9600u, 19200u, 38400u, 57600u, 115200u}) {
      for (uint32_t rate : RATES) {
        if (rate < 4 * baud) { Capture c = fresh(rate, 0xFF, 0xFF); if (rate < 3 * baud) CHECK(serialRead(c, 0, baud, out, sizeof out, bad, cut) == -1); continue; }
        const double from = 0.0031;
        const uint32_t samples = (uint32_t)((from + (full.size() * 10 + 4) / (double)baud) * rate) + 2;
        if (samples > 4000000) continue;
        Capture c = record(rate, samples, [&](uint32_t i) { return (uint8_t)(serialLevel(full, baud, from, i / (double)rate) ? 0x20 : 0); });
        if (c.full) continue;
        const int n = serialRead(c, 5, baud, out, sizeof out, bad, cut);
        const bool ok = n == (int)full.size() && bad == 0 && !memcmp(out, full.data(), full.size());
        if (!ok) printf("  baud %u at rate %u: got %d bytes, %u bad\n", baud, rate, n, bad);
        CHECK(ok);
      }
    }
    // a sender whose clock is 2 percent off is still read
    Capture c = record(100000, 60000, [&](uint32_t i) { return (uint8_t)(serialLevel(full, 9600 * 1.02, 0.01, i / 100000.0) ? 1 : 0); });
    CHECK(serialRead(c, 0, 9600, out, sizeof out, bad, cut) == (int)full.size() && bad == 0 && !memcmp(out, full.data(), full.size()));
    // twice the true speed gives rubbish, and bad stop bits say so
    CHECK(serialRead(c, 0, 19200, out, sizeof out, bad, cut) > 0 && bad > 0);
    // a quiet wire, a wire held low, and a text cut off in the middle
    Capture idle = record(100000, 5000, [](uint32_t) { return (uint8_t)1; });
    CHECK(serialRead(idle, 0, 9600, out, sizeof out, bad, cut) == 0);
    Capture low = record(100000, 5000, [](uint32_t) { return (uint8_t)0; });
    CHECK(serialRead(low, 0, 9600, out, sizeof out, bad, cut) == 0);
    Capture ending = record(100000, 1000 + 260, [&](uint32_t i) { return (uint8_t)(serialLevel(full, 9600, 0.01, i / 100000.0) ? 1 : 0); });
    CHECK(serialRead(ending, 0, 9600, out, sizeof out, bad, cut) == 2 && out[0] == 'H' && out[1] == 'e');
    // the room for the answer is never overrun
    uint8_t small[5] = {0, 0, 0, 0, 0x7E};
    Capture again = record(100000, 60000, [&](uint32_t i) { return (uint8_t)(serialLevel(full, 9600, 0.01, i / 100000.0) ? 1 : 0); });   // all captures here share one store
    CHECK(serialRead(again, 0, 9600, small, 4, bad, cut) == 4 && small[4] == 0x7E && !memcmp(small, "Hell", 4));
    // the capture that test/state.json shows on the pretend board: the same text twice on channel 2, next to a square wave on channel 1
    {
      const std::string hello = "Wire Scope\n";
      Capture demo = record(100000, 10000, [&](uint32_t i) {
        const double t = i / 100000.0;
        return (uint8_t)(((i % 100) < 25 ? 1 : 0) | ((serialLevel(hello, 9600, 0.003, t) && serialLevel(hello, 9600, 0.053, t)) ? 2 : 0) | (i >= 6200 ? 4 : 0));
      });
      CHECK(demo.count == 338 && serialRead(demo, 1, 9600, out, sizeof out, bad, cut) == 22 && bad == 0 && !memcmp(out, "Wire Scope\nWire Scope\n", 22));
      CHECK(measure(demo, 0).hz100(demo.rate) == 100000 && measure(demo, 0).even() && measure(demo, 2).rises == 1 && measure(demo, 2).high == 3800);
      CHECK(!measure(demo, 1).even() && measure(demo, 1).rises == 72);                 // a text is not a clock
    }
    // a capture that begins in the middle of a text: the broken first part is left out, the whole copies after it are read
    {
      const std::string hello = "Wire Scope\n";
      int cuts = 0;
      for (int k = 0; k < 40; k++) {
        const double into = 0.0003 + k * 0.00027;                      // how far into the first copy the capture begins
        Capture mid = record(100000, 15000, [&](uint32_t i) {
          const double t = i / 100000.0 + into;
          return (uint8_t)((serialLevel(hello, 9600, 0, t) && serialLevel(hello, 9600, 0.0615, t) && serialLevel(hello, 9600, 0.123, t)) ? 8 : 0);
        });
        const int n = serialRead(mid, 3, 9600, out, sizeof out, bad, cut);
        const bool tail = n >= 22 && !memcmp(out + n - 22, "Wire Scope\nWire Scope\n", 22);
        if (!tail || bad) { printf("  begun %.5f s into a text: %d bytes, %u bad, %u cut\n", into, n, bad, cut); CHECK(false); break; }
        if (cut) { cuts++; if (n != 22) { CHECK(false); break; } }
      }
      CHECK(cuts >= 20);                                               // most broken beginnings are noticed
      // a capture that began cleanly loses nothing, and a wrong speed is still reported as wrong
      Capture whole = record(100000, 15000, [&](uint32_t i) { const double t = i / 100000.0; return (uint8_t)((serialLevel(hello, 9600, 0.004, t) && serialLevel(hello, 9600, 0.0655, t)) ? 8 : 0); });
      CHECK(serialRead(whole, 3, 9600, out, sizeof out, bad, cut) == 22 && bad == 0 && cut == 0);
      CHECK(serialRead(whole, 3, 19200, out, sizeof out, bad, cut) > 0 && bad > 0);
      // started by the wire going low: the first level is high and the fall is at sample 1, so the first byte is whole
      Capture trig = record(100000, 3000, [&](uint32_t i) { return (uint8_t)(i == 0 || serialLevel(hello, 9600, 0.00001, i / 100000.0) ? 8 : 0); });
      CHECK(serialRead(trig, 3, 9600, out, sizeof out, bad, cut) == 11 && bad == 0 && cut == 0 && !memcmp(out, hello.data(), 11));
    }
    // noise never breaks the reader
    for (int round = 0; round < 300; round++) {
      uint8_t level = 0;
      Capture n = record(100000, 3000, [&](uint32_t) { if (rnd() % 5 == 0) level ^= 1; return level; });
      const int got = serialRead(n, 0, 1200 << (rnd() % 5), out, sizeof out, bad, cut);
      if (got < 0 || got > (int)sizeof out) { CHECK(false); break; }
    }
    checks++;
  }

  // the file for other programs
  {
    Capture c = fresh(200000, 0x05, 0x01);
    c.sample(1, 0x01); c.sample(2, 0x05); c.sample(3, 0x04); c.sample(9, 0x04);
    char out[600];
    size_t n = vcdHead(out, sizeof out, c);
    CHECK(std::string(out, n) == "$comment Wire Scope, 200000 samples a second $end\n$timescale 1 us $end\n$scope module wirescope $end\n$var wire 1 ! ch1 $end\n$var wire 1 # ch3 $end\n$upscope $end\n$enddefinitions $end\n#0\n1!\n0#\n");
    n = vcdStep(out, sizeof out, c, 0);
    CHECK(std::string(out, n) == "#10\n1#\n");
    n = vcdStep(out, sizeof out, c, 1);
    CHECK(std::string(out, n) == "#15\n0!\n");
    n = vcdEnd(out, sizeof out, c);
    CHECK(std::string(out, n) == "#50\n");
    CHECK(vcdHead(out, 40, c) == 0 && vcdStep(out, 3, c, 0) == 0);                // too little room: nothing, and no overrun
    Capture slow = fresh(1000, 0xFF, 0);
    slow.sample(9999999, 0xFF);
    n = vcdStep(out, sizeof out, slow, 0);
    CHECK(std::string(out, n).rfind("#9999999000\n", 0) == 0);                    // long times do not wrap round
  }

  if (failed) { printf("scope: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("scope: all %d checks passed\n", checks);
  return 0;
}
