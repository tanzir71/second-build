// Checks on a computer how Speed Log measures a download and what it calls slow.
//   g++ -std=c++17 test_speed.cpp -o test_speed && ./test_speed
// A pretend network delivers files at a speed we choose. Then we look at what the rules measured.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../firmware/speed_log/speed_logic.h"

using namespace speedlog;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// ---- the pretend network ----------------------------------------------------------------------
struct Line {
  std::vector<double> rate;        // bytes a second, for each connection
  std::vector<uint32_t> startMs;   // when each one delivers its first byte
  uint32_t each = 250000;          // bytes asked for on each connection
  uint32_t tick = 1;               // the board looks every so many milliseconds
  uint32_t diesAt = 0xFFFFFFFF;    // the line goes dead at this time
  uint64_t clock0 = 1000;          // what the board's millisecond clock shows at the start
};
struct Ran { Test test; uint32_t tookMs, all, measuredMs; };

static Ran run(const Line &l, Meter m = Meter()) {
  const int n = (int)l.rate.size();
  std::vector<double> owed(n, 0);
  std::vector<uint32_t> sent(n, 0);
  std::vector<bool> over(n, false);
  m.begin(n, (uint32_t)l.clock0);
  uint32_t t = 0;
  for (;; t += l.tick) {
    const uint32_t now = (uint32_t)(l.clock0 + t);
    if (m.done(now)) break;
    if (t >= l.diesAt) continue;
    for (int i = 0; i < n; i++) {
      if (over[i] || t < l.startMs[i]) continue;
      owed[i] += l.rate[i] * l.tick / 1000.0;
      if (t == l.startMs[i] && owed[i] < 1) owed[i] = 1;            // the first byte comes at the start
      uint32_t give = (uint32_t)owed[i];
      if (give > l.each - sent[i]) give = l.each - sent[i];
      owed[i] -= give;
      while (give) {                                                // the board reads at most one packet at a time
        const uint32_t piece = give > 1436 ? 1436 : give;
        m.got(i, piece, now);
        sent[i] += piece;
        give -= piece;
      }
      if (sent[i] >= l.each) { over[i] = true; m.end(i); }
    }
  }
  Ran r;
  r.test = m.result(12, (uint32_t)(l.clock0 + t));
  r.tookMs = t;
  r.all = m.all();
  r.measuredMs = m.measuredMs();
  return r;
}
static double units(const Line &l) { double sum = 0; for (double r : l.rate) sum += r; return sum * 8 / 10000; }   // the true speed, in steps of 10 kbit/s
static bool close(double got, double want, double percent = 2) { const double d = got > want ? got - want : want - got; return d <= want * percent / 100 + 1; }

static std::string head(int status, const char *text, bool crlf = true) {
  const std::string nl = crlf ? "\r\n" : "\n";
  return "HTTP/1.1 " + std::to_string(status) + " " + text + nl + "Date: Wed, 23 Dec 2026 10:25:41 GMT" + nl + "Content-Type: application/octet-stream" + nl +
         "Content-Length: 250000" + nl + "Connection: close" + nl + "Cache-Control: no-store, no-transform" + nl + "Vary: Origin" + nl + nl;
}

int main() {
  // ---- the units ----
  CHECK(toSpeed(125000, 1000) == 100);          // 125 kB in a second is 1 Mbit/s
  CHECK(toSpeed(1250000, 1000) == 1000);        // 10 Mbit/s
  CHECK(toSpeed(20000, 200) == 80);
  CHECK(toSpeed(1, 10000) == 1);                // very little is still not "failed"
  CHECK(toSpeed(1000, 0) == 0);
  CHECK(toSpeed(0xFFFFFFFF, 1) == 65535);       // the largest number that fits
  CHECK(sizeof(Test) == 8);

  // ---- the most the board can measure ----
  CHECK(limit(10, 4) == 1843);                  // 4 connections, 10 ms away: 18.4 Mbit/s
  CHECK(limit(20, 4) == 921);
  CHECK(limit(20, 1) == 230);
  CHECK(limit(60, 4) == 307);                   // a far server: 3 Mbit/s
  CHECK(limit(0, 4) == limit(1, 4));
  CHECK(limit(1, 6) == 27648 && limit(255, 1) == 18);
  {
    Test t = {0, 1500, 10, GOOD};
    CHECK(atLimit(t, 4));                       // 15 of 18.4: the line may well be faster
    t.speed = 1474; CHECK(!atLimit(t, 4));
    t.speed = 1475; CHECK(atLimit(t, 4));       // 80 % of the limit
    t.speed = 600; CHECK(!atLimit(t, 4));       // far below: this is the line, not the board
    t.speed = 1843; t.what = CUT_OFF; CHECK(!atLimit(t, 4));
  }

  // ---- what the page says about one test ----
  CHECK(mark({0, 1300, 10, GOOD}, 1400, 50, 4) == PLAIN);
  CHECK(mark({0, 600, 10, GOOD}, 1400, 50, 4) == SLOW);
  CHECK(mark({0, 1500, 10, GOOD}, 1400, 50, 4) == AT_LIMIT);
  CHECK(mark({0, 1500, 10, GOOD}, 0, 50, 4) == AT_LIMIT);        // no usual yet: nothing is slow, but the limit is the limit
  CHECK(mark({0, 300, 60, GOOD}, 1400, 50, 4) == SLOW);          // at the limit of a server that answers late, and slow: slow
  CHECK(mark({0, 300, 60, GOOD}, 0, 50, 4) == AT_LIMIT);
  CHECK(mark({0, 0, 10, NO_ANSWER}, 1400, 50, 4) == FAILED && mark({0, 0, 255, NO_WIFI}, 0, 50, 4) == FAILED);
  CHECK(mark({0, 1500, 10, GOOD}, 1400, 50, 6) == PLAIN);        // with six connections the limit is higher

  // ---- the lines in front of the file ----
  {
    const std::string file(3000, 'x');
    for (int status : {200, 206}) {
      const std::string h = head(status, status == 200 ? "OK" : "Partial Content"), all = h + file;
      for (size_t cut = 1; cut < h.size() + 40; cut++) {         // the answer comes in two pieces, split at every place
        Head hd;
        int a = hd.feed((const uint8_t *)all.data(), (int)cut);
        int b = hd.feed((const uint8_t *)all.data() + cut, (int)(all.size() - cut));
        if (!(hd.file() && hd.status == status && a + b == (int)h.size() && !hd.hopeless())) { CHECK(false); break; }
      }
      Head one;                                                  // and one byte at a time
      int inHead = 0;
      for (char c : all) inHead += one.feed((const uint8_t *)&c, 1);
      CHECK(one.file() && inHead == (int)h.size());
    }
    const std::string lf = head(200, "OK", false) + "\n\nxx";    // a server that ends its lines with one character
    Head a;
    CHECK(a.feed((const uint8_t *)lf.data(), (int)lf.size()) == (int)lf.size() - 4 && a.file());
    for (int status : {301, 302, 403, 404, 500, 503}) {          // an answer, but no file
      const std::string h = head(status, "Nope");
      Head b;
      b.feed((const uint8_t *)h.data(), (int)h.size());
      CHECK(b.done && !b.file() && b.hopeless() && b.status == status);
    }
    for (const char *wrong : {"SSH-2.0-OpenSSH_9\r\n\r\n", "<html>hello</html>\n\n", "HTTP/2 200\r\n\r\n", "HTTP/1.1 2x0 OK\r\n\r\n", "HTTP/1.1200 OK\r\n\r\n", "\r\n\r\n", "OK\n\n"}) {
      Head c;
      c.feed((const uint8_t *)wrong, (int)strlen(wrong));
      CHECK(c.status == 0 && !c.file() && c.hopeless());
    }
    Head shortest;
    CHECK(shortest.feed((const uint8_t *)"HTTP/1.0 200\r\n\r\nab", 18) == 16 && shortest.file());
    const std::string endless = "HTTP/1.1 200 OK\r\n" + std::string(5000, 'a');   // a head with no end
    Head d;
    CHECK(d.feed((const uint8_t *)endless.data(), (int)endless.size()) == Head::MAX_HEAD && !d.done && !d.file() && d.hopeless());
    CHECK(d.feed((const uint8_t *)"\r\n\r\n", 4) == 0 && !d.done);
    Head e;                                                      // nothing yet is not hopeless yet
    CHECK(!e.hopeless() && !e.file());
    e.feed((const uint8_t *)"HTTP/1.1 200 OK\r\nDate", 21);
    CHECK(!e.hopeless() && !e.file() && !e.done);
  }

  // ---- one test, by hand ----
  {
    Meter m;
    m.begin(2, 5000);
    CHECK(!m.done(5000));
    m.got(0, 1000, 5000);
    CHECK(m.measuredMs() == 0);
    m.got(1, 1000, 5010);                       // the second one starts: the measure begins, without these bytes
    m.got(0, 5000, 5110);
    m.got(1, 15000, 5210);
    CHECK(!m.done(5210) && m.measuredMs() == 200);
    Test t = m.result(7, 5210);
    CHECK(t.what == GOOD && t.speed == 80 && t.ms == 7);         // 20 000 bytes in 0.2 s: 800 kbit/s
    m.end(0);
    CHECK(m.done(5210));
    m.got(1, 9000, 5400);                       // what comes after the first one is done does not count
    t = m.result(7, 5400);
    CHECK(t.what == GOOD && t.speed == 80 && m.measuredMs() == 200);
    CHECK(m.all() == 31000 && m.of(0) == 6000 && m.of(1) == 25000 && m.of(2) == 0 && m.of(-1) == 0);
    m.got(5, 1000, 5400); m.got(-1, 1000, 5400); m.end(9);       // connections that do not exist
    CHECK(m.all() == 31000);
    m.begin(2, 9000);                           // and it starts clean the next time
    CHECK(m.all() == 0 && !m.done(9000) && m.result(7, 9000).what == CUT_OFF);
  }
  {
    Meter m;                                    // too short, or too little, is not trusted
    m.begin(1, 0);
    m.got(0, 100, 0); m.got(0, 50000, 99);
    CHECK(m.result(1, 99).what == CUT_OFF && m.result(1, 99).speed == 0);
    m.got(0, 100, 100);
    CHECK(m.result(1, 100).what == GOOD);
    Meter k;
    k.begin(1, 0);
    k.got(0, 100, 0); k.got(0, 15999, 500);
    CHECK(k.result(1, 500).what == CUT_OFF);
    k.got(0, 1, 500);
    CHECK(k.result(1, 500).what == GOOD);
    Meter z;
    z.begin(0, 0);                              // 0 connections is taken as one, 99 as six
    z.got(0, 100, 0); z.got(0, 30000, 300);
    CHECK(z.result(1, 300).what == GOOD);
    z.begin(99, 0);
    for (int i = 0; i < 6; i++) z.got(i, 100, 10);
    z.got(5, 30000, 400);
    CHECK(z.result(1, 400).what == GOOD);
  }

  // ---- the pretend network: is the number right? ----
  for (int n = 1; n <= MAX_STREAMS; n++) {
    for (double total : {8000.0, 16000.0, 40000.0, 125000.0, 400000.0, 1250000.0, 2300000.0, 5000000.0}) {   // 64 kbit/s to 40 Mbit/s
      for (uint32_t tick : {1u, 3u, 7u}) {
        Line l;
        l.rate.assign(n, total / n);
        l.startMs.assign(n, 0);
        l.each = 1000000 / n;
        l.tick = tick;
        const Ran r = run(l);
        // 2 % off is allowed, and one look of the board more or less
        if (!(r.test.what == GOOD && close(r.test.speed, units(l), 2 + 100.0 * tick / r.measuredMs) && r.tookMs <= 10000 + tick)) { printf("  n=%d total=%.0f tick=%u got %u want %.1f\n", n, total, tick, r.test.speed, units(l)); CHECK(false); }
        else checks++;
      }
    }
  }
  {
    Line l;                                     // they do not all start at once
    l.rate = {300000, 300000, 300000, 300000};
    l.startMs = {0, 30, 80, 150};
    Ran r = run(l);
    CHECK(r.test.what == GOOD && close(r.test.speed, 960));
    l.startMs = {400, 0, 250, 90};
    r = run(l);
    CHECK(r.test.what == GOOD && close(r.test.speed, 960));
    l.rate = {50000, 900000, 200000, 100000};   // and they are not equally fast
    l.startMs = {0, 30, 80, 150};
    r = run(l);
    CHECK(r.test.what == GOOD && close(r.test.speed, 1000));
    CHECK(r.measuredMs < 300);                  // it stops when the fast one is done, not after ten seconds
    l.rate = {2000, 2000, 2000, 2000};          // a very slow line: ten seconds, then stop with what there is
    l.startMs = {0, 500, 900, 1400};
    r = run(l);
    CHECK(r.test.what == GOOD && close(r.test.speed, 6.4) && r.tookMs >= 10000 && r.tookMs <= 10001 && r.all < 80000);
    l.rate = {300, 300, 300, 300};              // too slow to say anything: 9.6 kbit/s
    r = run(l);
    CHECK(r.test.what == CUT_OFF && r.test.speed == 0);
  }
  {
    Line l;                                     // the line dies in the middle
    l.rate = {100000, 100000, 100000, 100000};
    l.startMs = {0, 10, 20, 30};
    l.diesAt = 900;
    Ran r = run(l);
    CHECK(r.test.what == CUT_OFF && r.test.speed == 0 && r.tookMs >= 4890 && r.tookMs <= 4910);   // four seconds of nothing, then it gives up
    l.diesAt = 0;                               // never a byte
    r = run(l);
    CHECK(r.test.what == CUT_OFF && r.tookMs == 4000 && r.all == 0);
    l.diesAt = 0xFFFFFFFF;
    l.startMs = {0, 10, 20, 60000};             // one of the four never delivers
    r = run(l);
    CHECK(r.test.what == CUT_OFF && r.tookMs <= 10000);
    l.startMs = {0, 10, 20, 30};
    l.rate = {100000, 100000, 100000, 100000};
    l.each = 500;                               // a small page instead of the file
    r = run(l);
    CHECK(r.test.what == CUT_OFF);
    l.each = 250000;
    l.startMs = {0, 0, 0, 3000};                // the first is done before the last one starts
    l.rate = {200000, 200000, 200000, 200000};
    r = run(l);
    CHECK(r.test.what == CUT_OFF);
  }
  for (uint64_t back : {1ull, 150ull, 800ull, 5000ull, 9999ull}) {   // the millisecond clock runs over during a test
    Line l;
    l.rate = {150000, 150000, 150000, 150000};
    l.startMs = {0, 20, 40, 60};
    l.clock0 = 0x100000000ull - back;
    Ran r = run(l);
    CHECK(r.test.what == GOOD && close(r.test.speed, 480));
    l.rate = {2000, 2000, 2000, 2000};
    r = run(l);
    CHECK(r.test.what == GOOD && close(r.test.speed, 6.4) && r.tookMs <= 10001);
    l.diesAt = 300;
    r = run(l);
    CHECK(r.test.what == CUT_OFF && r.tookMs >= 4290 && r.tookMs <= 4310);
  }
  {
    srand(20261223);                            // many lines with numbers picked at random
    int wrong = 0, good = 0;
    for (int k = 0; k < 600; k++) {
      Line l;
      const int n = 1 + rand() % MAX_STREAMS;
      const double total = 20000 + rand() % 3000000;
      double left = total;
      for (int i = 0; i < n; i++) {
        const double part = i == n - 1 ? left : left * (0.2 + (rand() % 60) / 100.0);
        l.rate.push_back(part < 2000 ? 2000 : part);
        left -= part;
        if (left < 2000) left = 2000;
        l.startMs.push_back(rand() % 200);
      }
      l.each = (100000 + rand() % 900000) / n;
      l.tick = 1 + rand() % 6;
      l.clock0 = rand() % 2 ? 1000 : 0x100000000ull - rand() % 3000;
      const Ran r = run(l);
      if (r.test.what != GOOD) continue;        // too short to measure: allowed, and counted below
      good++;
      if (!close(r.test.speed, units(l), 2 + 100.0 * l.tick / r.measuredMs)) { wrong++; if (wrong < 4) printf("  random line %d: got %u want %.1f over %u ms\n", k, r.test.speed, units(l), r.measuredMs); }
    }
    CHECK(wrong == 0);
    CHECK(good > 400);
    printf("random lines: %d of 600 could be measured, %d of them wrong\n", good, wrong);
  }

  // ---- when the next test is ----
  {
    Plan p;
    CHECK(p.each() == 250000 && p.aDay() == 48000);              // 48 MB a day at most
    uint32_t up = 100;
    std::vector<uint32_t> ran;
    for (; up < 130; up++) CHECK(!p.due(up, false));             // no Wi-Fi yet: no test
    CHECK(p.wait(up) == 0);
    for (; up < 130 + 4 * 3600; up++) if (p.due(up, true)) ran.push_back(up);
    CHECK(ran.size() == 8 && ran[0] == 150);                     // the first one 20 seconds after the Wi-Fi works
    for (size_t i = 1; i < ran.size(); i++) CHECK(ran[i] - ran[i - 1] == 1800);
    CHECK(p.wait(up) == ran.back() + 1800 - up);
    up += 3 * 3600;                                              // the board was held up for three hours
    CHECK(p.due(up, true));
    int more = 0;
    for (uint32_t k = 1; k < 1800; k++) if (p.due(up + k, true)) more++;
    CHECK(more == 0 && p.due(up + 1800, true));                  // one test, not six in a row
    p.soon(up + 2000);                                           // someone asked for one now
    CHECK(p.wait(up + 2000) == 0 && p.due(up + 2000, true) && !p.due(up + 2001, true) && p.wait(up + 2001) == 1799);
    Plan q;                                                      // the stopwatch runs over
    q.every = 600;
    uint32_t t = 0xFFFFFFFF - 1000;
    int n = 0;
    for (uint32_t k = 0; k < 4000; k++) if (q.due(t + k, true)) n++;
    CHECK(n == 7);
    Plan f;
    f.every = 5; f.bytes = 10; f.streams = 0; f.fix();
    CHECK(f.every == 120 && f.bytes == 100000 && f.streams == 1);
    f.every = 999999; f.bytes = 99999999; f.streams = 40; f.fix();
    CHECK(f.every == 86400 && f.bytes == 4000000 && f.streams == 6 && f.each() == 666666 && f.aDay() == 4000);
    Plan d; d.fix();
    CHECK(d.every == 1800 && d.bytes == 1000000 && d.streams == 4);
  }

  // ---- the list ----
  {
    static Log log;
    const uint32_t T = 1798000000;
    CHECK(log.usual() == 0 && log.since(0, 50).tests == 0);
    for (int i = 0; i < 7; i++) log.add({0, (uint16_t)(1000 + i), 10, GOOD}, 50 + i, T + i * 1800);
    CHECK(log.usual() == 0);                                     // seven good tests are not enough to say what is usual
    CHECK(!Log::slow({0, 100, 10, GOOD}, log.usual(), 50));
    log.add({0, 0, 10, NO_ANSWER}, 60, T + 7 * 1800);
    CHECK(log.usual() == 0);                                     // a failed test does not count towards it
    log.add({0, 2000, 10, GOOD}, 61, T + 8 * 1800);
    CHECK(log.usual() == 1003);                                  // the middle of 1000..1006 and 2000: between 1003 and 1004
    CHECK(Log::slow({0, 501, 10, GOOD}, 1003, 50) && !Log::slow({0, 502, 10, GOOD}, 1003, 50));
    CHECK(!Log::slow({0, 0, 10, NO_ANSWER}, 1003, 50));           // failed is failed, not slow
    log.add({0, 300, 10, GOOD}, 62, T + 9 * 1800);
    Summary s = log.since(0, 50);
    CHECK(s.tests == 10 && s.good == 9 && s.failed == 1 && s.slow == 1 && s.best == 2000 && s.worst == 300 && s.middle == 1003);
    s = log.since(T + 8 * 1800, 50);
    CHECK(s.tests == 2 && s.good == 2 && s.failed == 0 && s.slow == 1 && s.best == 2000 && s.worst == 300 && s.middle == 1150);
    s = log.since(T + 7 * 1800 + 1, 50);
    CHECK(s.tests == 2);
    s = log.since(T + 99 * 1800, 50);
    CHECK(s.tests == 0 && s.middle == 0 && s.best == 0 && s.worst == 0);
    s = log.since(T + 7 * 1800, 50);                             // only a failed one and two good ones
    CHECK(s.tests == 3 && s.failed == 1 && s.middle == 1150);

    // it is kept through a power cut
    static uint8_t kept[sizeof(Test) * MAX_TESTS];
    memcpy(kept, log.list, log.bytes());
    static Log back;
    back.load(kept, log.bytes());
    CHECK(back.count == 10 && memcmp(back.list, log.list, log.bytes()) == 0 && back.usual() == log.usual());
    back.load(kept, log.bytes() - 3);                            // bytes that are not a list
    CHECK(back.count == 0);
    back.load(nullptr, 80);
    CHECK(back.count == 0);
    back.load(kept, sizeof kept + 8);
    CHECK(back.count == 0);
    kept[7] = 9;                                                 // a reason that does not exist
    back.load(kept, log.bytes());
    CHECK(back.count == 0);
    kept[7] = GOOD; kept[4] = kept[5] = 0;                       // "good" with no speed
    back.load(kept, log.bytes());
    CHECK(back.count == 0);
    back.load(kept, 0);
    CHECK(back.count == 0);
  }
  {
    static Log log;                                              // tests before the board knows the time
    log.add({0, 800, 10, GOOD}, 100, 0);
    log.add({0, 0, 10, NO_ANSWER}, 1900, 0);
    CHECK(log.list[0].at == 100 && log.list[1].at == 1900);
    CHECK(log.clockKnown(2000, 0) == 0 && log.clockKnown(2000, 1000) == 0);
    CHECK(log.clockKnown(2000, 1798000000) == 2);
    CHECK(log.list[0].at == 1798000000 - 1900 && log.list[1].at == 1798000000 - 100);
    CHECK(log.clockKnown(2100, 1798000100) == 0);                // once is enough
    log.add({0, 900, 10, GOOD}, 3700, 1798001700);
    CHECK(log.list[2].at == 1798001700);
    log.add({0, 700, 10, GOOD}, 5500, 0);                        // the clock was lost again
    static Log back;
    back.load(log.list, log.bytes());
    CHECK(back.count == 3 && back.list[2].speed == 900);         // after a restart, the one with no clock time is dropped
  }
  {
    static Log log;                                              // more than fits: the oldest goes
    const uint32_t T = 1798000000;
    for (int i = 0; i < MAX_TESTS + 25; i++) log.add({0, (uint16_t)(i + 1), 9, GOOD}, i, T + i * 1800);
    CHECK(log.count == MAX_TESTS && log.list[0].speed == 26 && log.list[MAX_TESTS - 1].speed == MAX_TESTS + 25);
    CHECK(log.bytes() == 2688);
    CHECK(log.usual() == (26 + MAX_TESTS + 25) / 2);
  }
  {
    srand(7);                                                    // many lists, against a second way to work it out
    int wrong = 0;
    for (int k = 0; k < 300; k++) {
      static Log log;
      log.count = 0;
      const uint32_t T = 1798000000 + rand() % 100000, step = 600 + rand() % 7200;
      const int n = rand() % 500, percent = 30 + rand() % 50;
      std::vector<Test> all;
      for (int i = 0; i < n; i++) {
        Test t = {0, 0, (uint8_t)(rand() % 256), (uint8_t)(rand() % 6 ? GOOD : 1 + rand() % 4)};
        if (t.what == GOOD) t.speed = (uint16_t)(1 + rand() % 3000);
        log.add(t, i, T + i * step);
        t.at = T + i * step;
        all.push_back(t);
        if ((int)all.size() > MAX_TESTS) all.erase(all.begin());
      }
      std::vector<uint16_t> week;
      for (const Test &t : all) if (t.what == GOOD && t.at + WEEK >= all.back().at) week.push_back(t.speed);
      std::sort(week.begin(), week.end());
      const uint16_t usual = (int)week.size() < MIN_FOR_USUAL ? 0 : week.size() % 2 ? week[week.size() / 2] : (uint16_t)((week[week.size() / 2 - 1] + week[week.size() / 2]) / 2);
      if (log.usual() != usual) wrong++;
      const uint32_t from = all.empty() ? 0 : all.back().at - rand() % 200000;
      Summary want = {0, 0, 0, 0, 0, 0xFFFF, 0};
      std::vector<uint16_t> day;
      for (const Test &t : all) {
        if (t.at < from) continue;
        want.tests++;
        if (t.what != GOOD) { want.failed++; continue; }
        want.good++;
        day.push_back(t.speed);
        if (t.speed > want.best) want.best = t.speed;
        if (t.speed < want.worst) want.worst = t.speed;
        if (usual && t.speed * 100 < usual * percent) want.slow++;
      }
      if (!want.good) want.worst = 0;
      std::sort(day.begin(), day.end());
      want.middle = day.empty() ? 0 : day.size() % 2 ? day[day.size() / 2] : (uint16_t)((day[day.size() / 2 - 1] + day[day.size() / 2]) / 2);
      const Summary got = log.since(from, percent);
      if (memcmp(&got, &want, sizeof got) != 0) wrong++;
    }
    CHECK(wrong == 0);
  }

  if (failed) { printf("speed: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("speed: all %d checks passed\n", checks);
  return 0;
}
