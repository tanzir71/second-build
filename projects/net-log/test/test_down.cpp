// Checks the rules of Net Log and Site Watch on a computer.
//   g++ -std=c++17 test_down.cpp -o test_down && ./test_down
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../firmware/net_log/down_logic.h"

using namespace downlog;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

static const uint32_t T0 = 1798000000;   // a clock time in December 2026

int main() {
  {  // all good: nothing happens
    Track t; Ended e;
    for (uint32_t up = 0; up < 3600; up += 30) CHECK(!t.check(true, up, 2, e));
    CHECK(!t.down && t.downFor(3600) == 0);
  }
  {  // one failed check is not an outage
    Track t; Ended e;
    CHECK(!t.check(true, 0, 2, e));
    CHECK(!t.check(false, 30, 2, e));
    CHECK(!t.down);
    CHECK(!t.check(true, 60, 2, e));
    CHECK(!t.down && t.fails == 0);
  }
  {  // two failed checks: an outage that began at the first of them
    Track t; Ended e;
    t.check(true, 0, 2, e);
    CHECK(!t.check(false, 30, 2, e));
    CHECK(!t.check(false, 60, 1, e));      // the reason of the first failed check stays
    CHECK(t.down && t.downFor(90) == 60);
    CHECK(!t.check(false, 90, 1, e));
    CHECK(t.check(true, 120, 2, e));
    CHECK(e.fromUp == 30 && e.toUp == 120 && e.what == 2);
    CHECK(!t.down && t.downFor(150) == 0);
    CHECK(!t.check(true, 150, 2, e));      // it ends only once
  }
  {  // with a clock, an ended outage goes straight into the list with the right times
    Log log; Ended e = {30, 120, 2};
    CHECK(log.ended(e, 125, T0));
    CHECK(log.count == 1 && log.waiting == 0);
    CHECK(log.list[0].to == T0 - 5 && log.list[0].from == T0 - 95 && log.list[0].what == 2);
  }
  {  // without a clock it waits, and gets the right times later
    Log log; Ended a = {30, 120, 1}, b = {300, 900, 2};
    CHECK(!log.ended(a, 120, 0));
    CHECK(!log.ended(b, 900, 12345));      // a clock from 1970 is no clock
    CHECK(log.count == 0 && log.waiting == 2);
    CHECK(log.clockKnown(1000, 0) == 0 && log.waiting == 2);
    CHECK(log.clockKnown(1000, T0) == 2);
    CHECK(log.count == 2 && log.waiting == 0);
    CHECK(log.list[0].from == T0 - 970 && log.list[0].to == T0 - 880 && log.list[0].what == 1);
    CHECK(log.list[1].from == T0 - 700 && log.list[1].to == T0 - 100 && log.list[1].what == 2);
    CHECK(log.clockKnown(1100, T0 + 100) == 0);
  }
  {  // more waiting than there is room for: the oldest goes
    Log log;
    for (uint32_t i = 0; i < 11; i++) { Ended e = {i * 100, i * 100 + 60, i}; log.ended(e, i * 100 + 60, 0); }
    CHECK(log.waiting == MAX_WAITING);
    CHECK(log.wait[0].what == 3 && log.wait[MAX_WAITING - 1].what == 10);
    CHECK(log.clockKnown(2000, T0) == MAX_WAITING && log.count == MAX_WAITING);
  }
  {  // a full list drops its oldest entry
    Log log;
    for (uint32_t i = 0; i < MAX_OUTAGES + 5; i++) { Ended e = {i * 100, i * 100 + 60, i}; log.ended(e, i * 100 + 60, T0 + i * 100); }
    CHECK(log.count == MAX_OUTAGES);
    CHECK(log.list[0].what == 5 && log.list[MAX_OUTAGES - 1].what == MAX_OUTAGES + 4);
  }
  {  // saved bytes come back, and rubbish is refused
    Log log, back;
    for (uint32_t i = 0; i < 3; i++) { Ended e = {i * 100, i * 100 + 60, i}; log.ended(e, i * 100 + 60, T0 + i * 100); }
    back.load(log.list, log.bytes());
    CHECK(back.count == 3 && back.list[2].what == 2 && back.list[2].from == log.list[2].from);
    back.load(log.list, log.bytes() - 1);
    CHECK(back.count == 0);
    Outage bad[1] = {{5, 4, 0}};
    back.load(bad, sizeof bad);
    CHECK(back.count == 0);
    back.load(nullptr, 0);
    CHECK(back.count == 0);
  }
  {  // a month on a pretend board: random outages, checked every 30 seconds, clock known after 10 minutes
    srand(7);
    Track t; Log log; Ended e;
    std::vector<Outage> truth;
    bool ok = true, clock = false;
    uint32_t change = 0, firstBad = 0;
    int badChecks = 0;
    const uint32_t start = T0;                       // clock time when the stopwatch was at 0
    for (uint32_t up = 0; up < 30u * 86400; up += 30) {
      if (up >= change) { ok = !ok || up == 0; change = up + (ok ? 600 + rand() % 40000 : 20 + rand() % 3000); }
      const uint32_t now = up >= 600 ? start + up : 0;
      if (!clock && now) { clock = true; log.clockKnown(up, now); }
      if (!ok) { if (badChecks++ == 0) firstBad = up; }
      else { if (badChecks >= START_AFTER) truth.push_back({start + firstBad, start + up, 2}); badChecks = 0; }
      if (t.check(ok, up, 2, e)) log.ended(e, up, now);
    }
    CHECK(truth.size() > 30);
    const size_t n = truth.size() < (size_t)MAX_OUTAGES ? truth.size() : (size_t)MAX_OUTAGES;
    CHECK((size_t)log.count == n);
    for (size_t i = 0; i < n && i < (size_t)log.count; i++) {
      const Outage &want = truth[truth.size() - n + i], &got = log.list[log.count - n + i];
      CHECK(want.from == got.from && want.to == got.to);
    }
  }
  if (failed) { printf("down: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("down: all %d checks passed\n", checks);
  return 0;
}
