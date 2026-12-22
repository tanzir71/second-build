// What did the finger do on the button: short presses, a long hold, or a very long hold?
// No Arduino code in here, so the same file runs in the test on a computer.
// The same file is in Slide Key and Type Key.
#pragma once
#include <stdint.h>

namespace press {

const int LONG_HOLD = -1, VERY_LONG_HOLD = -2;

struct Button {
  uint16_t settleMs = 30;        // a contact that bounces has to be steady this long
  uint16_t longMs = 500;         // held this long or more: a long hold
  uint16_t veryLongMs = 2000;    // held this long or more: a very long hold
  uint16_t gapMs = 0;            // how long to wait for another short press. 0: every short press counts alone, at once

  // Call this often with the button's level (true = pressed) and the time in milliseconds.
  // Returns 0 for nothing, 1 or more for that many short presses, LONG_HOLD or VERY_LONG_HOLD when a hold ends.
  int tick(bool pressed, uint32_t ms) {
    if (pressed != raw) { raw = pressed; changedAt = ms; }
    if (raw != down && ms - changedAt >= settleMs) {
      down = raw;
      if (down) {
        downAt = ms;
      } else {
        const uint32_t held = ms - downAt;
        if (held >= veryLongMs) { count = 0; return VERY_LONG_HOLD; }
        if (held >= longMs) { count = 0; return LONG_HOLD; }
        count++;
        upAt = ms;
      }
    }
    if (!down && count && ms - upAt >= gapMs) {
      const int n = count;
      count = 0;
      return n;
    }
    return 0;
  }
  // While the button is down: 0 for a short press so far, 1 once it is a long hold, 2 once it is a very long one.
  // Use it to blink a light, so the hand knows when to let go.
  int holding(uint32_t ms) const {
    if (!down) return 0;
    const uint32_t held = ms - downAt;
    return held >= veryLongMs ? 2 : held >= longMs ? 1 : 0;
  }

  bool raw = false, down = false;
  uint32_t changedAt = 0, downAt = 0, upAt = 0;
  uint8_t count = 0;
};

}  // namespace press
