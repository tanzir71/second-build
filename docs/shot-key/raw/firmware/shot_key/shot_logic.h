// Shot Key's rules: what a press starts, when each photo is taken, and what the light shows.
// No Arduino code in here, so the same file runs in the test on a computer.
#pragma once
#include <stdint.h>

namespace shot {

// ---- 1. What the board tells the phone about itself -------------------------------------
// A remote with two buttons: louder and quieter. A camera app takes a photo when it gets one of them.
// There is no keyboard in here on purpose. A phone that sees a keyboard hides its own keys on the screen.
const uint8_t REPORT_ID = 1;
const uint8_t REPORT_MAP[] = {
  0x05, 0x0C,        // the table of "consumer" buttons: sound, music and the like
  0x09, 0x01,        // a remote control
  0xA1, 0x01,        // start of its description
  0x85, REPORT_ID,   //   every message starts with this number
  0x15, 0x00,        //   a button is 0
  0x25, 0x01,        //   or 1
  0x09, 0xE9,        //   button 1: louder
  0x09, 0xEA,        //   button 2: quieter
  0x75, 0x01,        //   one bit each
  0x95, 0x02,        //   two of them
  0x81, 0x02,        //   sent to the phone as they are
  0x95, 0x06,        //   six bits that fill the byte
  0x81, 0x01,        //   and mean nothing
  0xC0,              // end
};
enum Key : uint8_t { LOUDER = 0x01, QUIETER = 0x02 };
// The one byte that goes to the phone: the key held down, or nothing.
inline uint8_t report(Key key, bool down) { return down ? (uint8_t)key : 0; }

// ---- 2. The numbers you can change in config.h -------------------------------------------
struct Plan {
  uint16_t waitS = 10;       // a long press: wait this many seconds, so you can walk into the picture
  uint16_t shots = 3;        // then take this many photos
  uint16_t gapS = 2;         // this many seconds apart
  uint16_t everyS = 5;       // a very long press: one photo every this many seconds
  uint16_t stopAfter = 300;  // and stop by itself after this many. 0: never
  uint16_t tapMs = 80;       // how long the key stays down for one photo

  // Numbers that make no sense are pulled back to ones that do.
  void fix() {
    waitS = waitS < 1 ? 1 : waitS > 600 ? 600 : waitS;
    shots = shots < 1 ? 1 : shots > 50 ? 50 : shots;
    gapS = gapS < 1 ? 1 : gapS > 60 ? 60 : gapS;
    everyS = everyS < 1 ? 1 : everyS > 3600 ? 3600 : everyS;
    tapMs = tapMs < 30 ? 30 : tapMs > 300 ? 300 : tapMs;
  }
};

// ---- 3. The remote -------------------------------------------------------------------------
enum Mode : uint8_t { IDLE, WAITING, SERIES, EVERY };
enum Press : uint8_t { NO_PRESS, SHORT, LONG, VERY_LONG };
enum Send : int8_t { KEY_UP = -1, NOTHING = 0, KEY_DOWN = 1 };

struct Remote {
  Plan plan;
  Mode mode = IDLE;
  uint32_t total = 0;        // photos since the board got power
  uint32_t missed = 0;       // presses that went nowhere, because no phone was connected

  // Call this every few milliseconds.
  //   press:  what the finger just finished doing on the button, or NO_PRESS
  //   linked: is a phone connected right now?
  // It answers what to send to the phone: the key goes down, the key goes up, or nothing.
  Send tick(Press press, bool linked, uint32_t now) {
    if (!linked) {
      // No phone: nothing runs on, and nothing is kept for later. A photo never comes as a surprise.
      if (press != NO_PRESS) missed++;
      mode = IDLE;
      down = flashed = false;
      return NOTHING;
    }
    // A key that is down comes up before anything else happens.
    if (down) {
      if (now - downAt < plan.tapMs) { if (press != NO_PRESS && mode != IDLE) mode = IDLE; return NOTHING; }
      down = false;
      if (press != NO_PRESS && mode != IDLE) mode = IDLE;
      return KEY_UP;
    }
    if (press != NO_PRESS) {
      if (mode != IDLE) { mode = IDLE; return NOTHING; }      // any press stops what is running
      if (press == SHORT) return take(now);
      if (press == LONG) {
        mode = WAITING;
        startedAt = now;
        nextAt = now + (uint32_t)plan.waitS * 1000;
        left = plan.shots;
        return NOTHING;
      }
      mode = EVERY;                                           // a very long press: the first photo at once
      taken = 0;
      nextAt = now;
    }
    if (mode == IDLE || (int32_t)(now - nextAt) < 0) return NOTHING;

    if (mode == EVERY) {
      taken++;
      nextAt += (uint32_t)plan.everyS * 1000;
      // If the board was held up, it does not take the photos it missed in a row. It starts counting again.
      if ((int32_t)(now - nextAt) >= 0) nextAt = now + (uint32_t)plan.everyS * 1000;
      if (plan.stopAfter && taken >= plan.stopAfter) mode = IDLE;
    } else {                                                  // WAITING or SERIES
      left--;
      nextAt += (uint32_t)plan.gapS * 1000;
      if ((int32_t)(now - nextAt) >= 0) nextAt = now + (uint32_t)plan.gapS * 1000;
      mode = left ? SERIES : IDLE;
    }
    return take(now);
  }

  // Seconds until the first photo, while it waits. 0 when it does not wait.
  uint32_t secondsLeft(uint32_t now) const {
    if (mode != WAITING || (int32_t)(nextAt - now) <= 0) return 0;
    return (nextAt - now + 999) / 1000;
  }

  // The small light on the board.
  //   holding: 0, or 1 once the button is held long enough for a long press, 2 for a very long one
  bool light(bool linked, int holding, uint32_t now) const {
    if (holding == 2) return (now / 80) % 2;                  // flickers: let go now for "one photo every few seconds"
    if (holding == 1) return true;                            // on: let go now for "wait, then take photos"
    if (!linked) return (now / 700) % 2;                      // slow blink: it waits for a phone
    if (flashed && now - flashAt < FLASH_MS) return true;     // a photo was just taken
    if (mode == WAITING) {
      const uint32_t togo = nextAt - now;
      if (togo <= 3000) return (togo / 125) % 2;              // the last three seconds: fast
      return (now - startedAt) % 1000 < 100;                  // before that: one short blink a second
    }
    return false;
  }

  static const uint32_t FLASH_MS = 150;

 private:
  Send take(uint32_t now) {
    down = true;
    downAt = now;
    flashed = true;
    flashAt = now;
    total++;
    return KEY_DOWN;
  }
  bool down = false, flashed = false;
  uint32_t downAt = 0, flashAt = 0, nextAt = 0, startedAt = 0;
  uint16_t left = 0;
  uint32_t taken = 0;
};

}  // namespace shot
