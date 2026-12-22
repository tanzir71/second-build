// Checks on a computer when Stay Awake nudges the pointer and when it stops.
//   g++ -std=c++17 test_awake.cpp -o test_awake && ./test_awake
#include <cstdio>

#include "../firmware/stay_awake/awake_logic.h"

using namespace awake;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

int main() {
  {  // off: nothing ever happens
    Plan p;
    for (uint32_t up = 0; up < 3600; up++) CHECK(!p.tick(up));
  }
  {  // on: the first nudge at once, then one every 50 seconds, and never a gap longer than that
    Plan p;
    p.start(100);
    int nudges = 0; uint32_t last = 0, longest = 0;
    for (uint32_t up = 100; up < 100 + 3600; up++) {
      if (!p.tick(up)) continue;
      if (nudges == 0) CHECK(up == 100);
      else if (up - last > longest) longest = up - last;
      last = up;
      nudges++;
    }
    CHECK(nudges == 72 && longest == 50);
  }
  {  // it stops by itself after the hours are over, and says how long is left
    Plan p; p.stopAfterS = 8 * 3600;
    p.start(40);
    CHECK(p.left(40) == 8 * 3600 && p.left(40 + 3600) == 7 * 3600);
    int nudges = 0;
    for (uint32_t up = 40; up < 40 + 10 * 3600; up++) nudges += p.tick(up);
    CHECK(nudges == 8 * 3600 / 50 && !p.on && p.left(40 + 10 * 3600) == 0);
    p.start(40 + 10 * 3600);                       // a press starts a fresh eight hours
    CHECK(p.on && p.left(40 + 10 * 3600) == 8 * 3600 && p.tick(40 + 10 * 3600));
  }
  {  // the button: on, off, on
    Plan p;
    p.toggle(10);
    CHECK(p.on && p.tick(10) && !p.tick(11));
    p.toggle(20);
    CHECK(!p.on && !p.tick(100) && p.left(100) == 0);
    p.toggle(200);
    CHECK(p.on && p.tick(200));
  }
  {  // a board that is checked only now and then still nudges, late but not twice
    Plan p;
    p.start(0);
    CHECK(p.tick(0) && !p.tick(49) && p.tick(130) && !p.tick(131) && !p.tick(179) && p.tick(180));
  }
  {  // 136 years of seconds later the counter starts again at 0. Nothing breaks
    Plan p; p.stopAfterS = 3600;
    const uint32_t start = 0xFFFFFFFFu - 100;
    p.start(start);
    int nudges = 0;
    for (uint32_t i = 0; i < 3600; i++) nudges += p.tick(start + i);
    CHECK(nudges == 72 && p.on);
    CHECK(!p.tick(start + 3600) && !p.on);
  }
  if (failed) { printf("awake: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("awake: all %d checks passed\n", checks);
  return 0;
}
