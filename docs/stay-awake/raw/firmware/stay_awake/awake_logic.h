// When does Stay Awake nudge the pointer, and when does it stop by itself?
// No Arduino code in here, so the same file runs in the test on a computer.
#pragma once
#include <stdint.h>

namespace awake {

struct Plan {
  uint32_t everyS = 50;        // seconds between nudges. Screens lock after a minute at the soonest
  uint32_t stopAfterS = 0;     // switch off by itself after this many seconds. 0: never
  bool on = false;
  uint32_t startedAt = 0, lastAt = 0;

  void start(uint32_t up) { on = true; startedAt = up; lastAt = up - everyS; }   // the first nudge comes at once
  void stop() { on = false; }
  void toggle(uint32_t up) { if (on) stop(); else start(up); }

  // Call this once a second or more often, with the seconds since the board started. Returns true when it is time to nudge.
  bool tick(uint32_t up) {
    if (!on) return false;
    if (stopAfterS && up - startedAt >= stopAfterS) { on = false; return false; }
    if (up - lastAt < everyS) return false;
    lastAt = up;
    return true;
  }
  // Seconds until it stops by itself. 0 when it is off or never stops.
  uint32_t left(uint32_t up) const {
    if (!on || !stopAfterS) return 0;
    const uint32_t ran = up - startedAt;
    return ran >= stopAfterS ? 0 : stopAfterS - ran;
  }
};

}  // namespace awake
