// Checks the rules of Power Log on a computer.
//   g++ -std=c++17 test_cuts.cpp -o test_cuts && ./test_cuts
#include <cstdio>
#include <cstdlib>

#include "../firmware/power_log/cut_logic.h"

using namespace powerlog;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// A pretend board. Time moves when we say so, and the power goes when we say so.
struct Board {
  // kept in flash
  uint32_t alive = 0, blind = 0;
  Log log;
  // lost when the power goes
  uint32_t up = 0, blindBefore = 0, lastAlive = 0;
  bool clock = false;

  void start() { up = 0; clock = false; lastAlive = alive; blindBefore = blind; }
  // the board runs for some seconds, saving once a minute like the real one
  void run(uint32_t seconds, uint32_t &world) {
    for (uint32_t i = 0; i < seconds; i++) {
      world++;
      up++;
      if (up % 60 == 0) {
        if (clock) alive = world; else blind = blindBefore + up;
      }
    }
  }
  bool learnTime(uint32_t world) {
    clock = true;
    Cut c;
    const bool cut = cutAfterStart(lastAlive, world, up, blindBefore, c);
    if (cut) log.add(c);
    blind = 0;
    alive = world;
    return cut;
  }
};

int main() {
  const uint32_t T = 1797900000;  // a day in December 2026
  Cut c;

  // ---- the one sum ----
  CHECK(cutAfterStart(T, T + 3600, 30, 0, c));
  CHECK(c.from == T && c.to == T + 3570 && c.on == 0 && secondsOff(c) == 3570);
  CHECK(!cutAfterStart(0, T, 30, 0, c));               // first start ever: nothing to compare with
  CHECK(!cutAfterStart(T, 5000, 30, 0, c));            // the clock is not set
  CHECK(!cutAfterStart(T, T + 100, 30, 0, c));         // off for 70 seconds: a restart
  CHECK(!cutAfterStart(T, T + 149, 30, 0, c));         // 119 seconds
  CHECK(cutAfterStart(T, T + 150, 30, 0, c));          // 120 seconds counts
  CHECK(!cutAfterStart(T, T - 500, 30, 0, c));         // the clock went backwards
  CHECK(!cutAfterStart(T, T + 10, 30, 0, c));          // it started before the last note: impossible
  CHECK(!cutAfterStart(T, T + 3600, T + 7200, 0, c));  // running longer than time exists
  // the board ran for 20 minutes in between with no clock: 40 minutes without power, not 60
  CHECK(cutAfterStart(T, T + 3630, 30, 1200, c) && c.on == 1200 && secondsOff(c) == 2400);
  // it was running nearly the whole time, only without a clock: not a cut
  CHECK(!cutAfterStart(T, T + 3630, 30, 3550, c));
  CHECK(!cutAfterStart(T, T + 3630, 30, 99999, c));    // more blind time than the gap is cut down to the gap

  // ---- a phone's clock ----
  CHECK(phoneTimeOk(T, 0));
  CHECK(!phoneTimeOk(1000, 0));                        // a phone that thinks it is 1970
  CHECK(phoneTimeOk(T + 5, T));
  CHECK(phoneTimeOk(T - 200, T));                      // a few minutes behind is fine
  CHECK(!phoneTimeOk(T - 86400, T));                   // a day behind our last note is not

  // ---- a whole week on a pretend board ----
  {
    Board b;
    uint32_t world = T;
    b.start();
    CHECK(!b.learnTime(world));                        // first start: no cut
    b.run(5 * 3600, world);                            // five hours of power
    const uint32_t went = world;
    world += 2 * 3600;                                 // two hours dark
    b.start();
    b.run(20, world);                                  // the router takes 20 seconds
    CHECK(b.learnTime(world));
    CHECK(b.log.count == 1);
    CHECK(b.log.cuts[0].from == went);
    CHECK(b.log.cuts[0].to == went + 2 * 3600);
    CHECK(secondsOff(b.log.cuts[0]) == 2 * 3600);

    // the saved time is up to a minute old when the power goes
    b.run(90, world);                                  // the last note is 50 seconds old when it goes dark
    const uint32_t went2 = world;
    world += 600;
    b.start();
    b.run(5, world);
    CHECK(b.learnTime(world));
    CHECK(b.log.count == 2);
    CHECK(went2 - b.log.cuts[1].from == 50);           // it starts the cut at the last note
    CHECK(b.log.cuts[1].to == went2 + 600);

    // a flicker: off for 20 seconds
    b.run(300, world);
    world += 20;
    b.start();
    b.run(3, world);
    CHECK(!b.learnTime(world));
    CHECK(b.log.count == 2);

    // nobody tells it the time for two starts in a row, then a phone does
    b.run(600, world);
    const uint32_t went3 = world;
    world += 1800;                                     // dark for 30 minutes
    b.start();
    b.run(900, world);                                 // on for 15 minutes, no clock
    world += 3600;                                     // dark for an hour
    b.start();
    b.run(600, world);                                 // on for 10 minutes, then a phone opens the page
    CHECK(b.learnTime(world));
    CHECK(b.log.count == 3);
    CHECK(went3 - b.log.cuts[2].from == 3);            // the last note was 3 seconds old
    CHECK(b.log.cuts[2].to == world - 600);
    CHECK(b.log.cuts[2].on == 900);
    CHECK(secondsOff(b.log.cuts[2]) == 1800 + 3600 + 3);
    CHECK(b.blind == 0);

    // and the next cut is clean again
    b.run(120, world);
    world += 500;
    b.start();
    b.run(10, world);
    CHECK(b.learnTime(world));
    CHECK(b.log.cuts[3].on == 0 && secondsOff(b.log.cuts[3]) == 500);
  }

  // ---- the list ----
  {
    Log log;
    for (int i = 0; i < MAX_CUTS + 25; i++) log.add({T + (uint32_t)i * 1000, T + (uint32_t)i * 1000 + 300, 0});
    CHECK(log.count == MAX_CUTS);
    CHECK(log.cuts[0].from == T + 25 * 1000);          // the 25 oldest are gone
    CHECK(log.cuts[MAX_CUTS - 1].from == T + (uint32_t)(MAX_CUTS + 24) * 1000);
    for (int i = 1; i < log.count; i++) CHECK(log.cuts[i].from > log.cuts[i - 1].from);

    // out to flash and back
    Log back;
    back.load((const uint8_t *)log.cuts, log.bytes());
    CHECK(back.count == log.count);
    CHECK(memcmp(back.cuts, log.cuts, log.bytes()) == 0);

    // half a record at the end, and records that make no sense, are left out
    Cut mixed[4] = {{T, T + 60, 0}, {5, 10, 0}, {T + 500, T + 400, 0}, {T + 900, T + 1000, 500}};
    back.load((const uint8_t *)mixed, sizeof mixed - 3);
    CHECK(back.count == 1 && back.cuts[0].from == T);
    back.load((const uint8_t *)mixed, sizeof mixed);
    CHECK(back.count == 1);                            // the last one claims more "on" time than it lasted
    back.load(nullptr, 0);
    CHECK(back.count == 0);
    static uint8_t big[sizeof(Cut) * (MAX_CUTS + 10)];
    for (int i = 0; i < MAX_CUTS + 10; i++) { Cut k = {T + (uint32_t)i, T + (uint32_t)i + 200, 0}; memcpy(big + i * sizeof k, &k, sizeof k); }
    back.load(big, sizeof big);
    CHECK(back.count == MAX_CUTS);                     // never more than fits
  }

  // ---- many random days: the time written down is never more than the truth plus a minute ----
  srand(7);
  for (int round = 0; round < 2000; round++) {
    Board b;
    uint32_t world = T + (uint32_t)(rand() % 100000);
    b.start();
    b.learnTime(world);
    const uint32_t onFor = 60 + (uint32_t)(rand() % 20000);
    b.run(onFor, world);
    const uint32_t dark = (uint32_t)(rand() % 20000);
    world += dark;
    b.start();
    const uint32_t wait = (uint32_t)(rand() % 300);
    b.run(wait, world);
    const bool cut = b.learnTime(world);
    if (dark >= SHORT_GAP) {
      CHECK(cut);
      if (cut) {
        const uint32_t written = secondsOff(b.log.cuts[0]);
        CHECK(written >= dark && written < dark + 60);
        CHECK(b.log.cuts[0].to == world - wait);
      }
    } else if (cut) {
      CHECK(secondsOff(b.log.cuts[0]) < dark + 60);    // a flicker right after a note can look like a short cut
    }
  }

  printf(failed ? "cuts: %d of %d checks failed\n" : "cuts: all %d checks passed\n", failed ? failed : checks, checks);
  return failed ? 1 : 0;
}
