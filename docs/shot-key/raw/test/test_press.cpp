// Checks on a computer how the button is read. The same file is in Slide Key, Type Key and Shot Key.
//   g++ -std=c++17 test_press.cpp -o test_press && ./test_press
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../firmware/shot_key/press_logic.h"

using namespace press;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// Plays a list of (level, for how many milliseconds) and collects what the button reports, with the time of each report.
struct Seen { int what; uint32_t at; };
static std::vector<Seen> play(Button &b, std::vector<std::pair<bool, uint32_t>> script, uint32_t &ms, bool bounce = false) {
  std::vector<Seen> out;
  for (auto [level, length] : script) {
    for (uint32_t t = 0; t < length; t += 4) {
      bool now = level;
      if (bounce && t < 12) now = (rand() % 2) != 0;        // a real contact chatters for a few milliseconds
      const int w = b.tick(now, ms);
      if (w) out.push_back({w, ms});
      ms += 4;
    }
  }
  return out;
}

int main() {
  {  // a clicker: every short press counts at once, on release
    Button b; uint32_t ms = 1000;
    auto seen = play(b, {{false, 200}, {true, 120}, {false, 400}}, ms);
    CHECK(seen.size() == 1 && seen[0].what == 1);
    CHECK(seen[0].at >= 1320 && seen[0].at <= 1360);         // about 30 ms after the finger lifts, not later
    seen = play(b, {{true, 100}, {false, 100}, {true, 100}, {false, 300}}, ms);
    CHECK(seen.size() == 2 && seen[0].what == 1 && seen[1].what == 1);
  }
  {  // long and very long holds report when the finger lifts
    Button b; uint32_t ms = 0;
    auto seen = play(b, {{false, 100}, {true, 700}, {false, 300}}, ms);
    CHECK(seen.size() == 1 && seen[0].what == LONG_HOLD);
    seen = play(b, {{true, 2400}, {false, 300}}, ms);
    CHECK(seen.size() == 1 && seen[0].what == VERY_LONG_HOLD);
    seen = play(b, {{true, 490}, {false, 300}}, ms);          // 490 pressed, minus the 30 it took to settle: short
    CHECK(seen.size() == 1 && seen[0].what == 1);
  }
  {  // the light knows how long the finger has been down
    Button b; uint32_t ms = 0;
    play(b, {{false, 100}, {true, 300}}, ms);
    CHECK(b.holding(ms) == 0);
    play(b, {{true, 400}}, ms);
    CHECK(b.holding(ms) == 1);
    play(b, {{true, 1600}}, ms);
    CHECK(b.holding(ms) == 2);
    play(b, {{false, 100}}, ms);
    CHECK(b.holding(ms) == 0);
  }
  {  // a chattering contact is one press, and a spike shorter than the settle time is none
    srand(3);
    Button b; uint32_t ms = 0;
    int total = 0;
    for (int i = 0; i < 200; i++) {
      auto seen = play(b, {{true, 150}, {false, 250}}, ms, true);
      total += (int)seen.size();
      for (auto &s : seen) CHECK(s.what == 1);
    }
    CHECK(total == 200);
    auto seen = play(b, {{true, 12}, {false, 300}, {true, 20}, {false, 300}}, ms);
    CHECK(seen.empty());
  }
  {  // counting presses: one, two, three and four, each reported once the hand has stopped
    Button b; b.gapMs = 350; uint32_t ms = 0;
    for (int n = 1; n <= 4; n++) {
      std::vector<std::pair<bool, uint32_t>> script = {{false, 100}};
      for (int i = 0; i < n; i++) { script.push_back({true, 90}); script.push_back({false, 140}); }
      script.push_back({false, 600});
      auto seen = play(b, script, ms);
      CHECK(seen.size() == 1 && seen[0].what == n);
    }
    auto seen = play(b, {{true, 90}, {false, 500}, {true, 90}, {false, 500}}, ms);     // two slow presses are two single ones
    CHECK(seen.size() == 2 && seen[0].what == 1 && seen[1].what == 1);
    seen = play(b, {{true, 90}, {false, 100}, {true, 800}, {false, 500}}, ms);          // a hold wipes the count before it
    CHECK(seen.size() == 1 && seen[0].what == LONG_HOLD);
  }
  {  // the clock running over after 49 days changes nothing
    Button b; uint32_t ms = 0xFFFFFFFFu - 300;
    auto seen = play(b, {{false, 100}, {true, 120}, {false, 400}, {true, 700}, {false, 300}}, ms);
    CHECK(seen.size() == 2 && seen[0].what == 1 && seen[1].what == LONG_HOLD);
  }
  if (failed) { printf("press: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("press: all %d checks passed\n", checks);
  return 0;
}
