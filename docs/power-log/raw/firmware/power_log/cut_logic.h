// The rules of Power Log, with no Arduino in them, so a computer can test them.
// Tested in ../../test/test_cuts.cpp
//
// The board cannot see the power go. It only knows two things when it starts again:
// the last time it wrote "the power is on", and how long it has been running since.
// From those two it works out when the power went and when it came back.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace powerlog {

const uint32_t REAL_TIME = 1700000000;  // a time before November 2023 means "the clock is not set"
const uint32_t SHORT_GAP = 120;         // off for less than this is a restart, not a power cut
const uint32_t PHONE_SLACK = 300;       // a phone's clock may be this far behind our last note
const int MAX_CUTS = 200;

struct Cut {
  uint32_t from;  // the last time the board wrote "the power is on" before it went dark
  uint32_t to;    // the time the board started again and learned the time
  uint32_t on;    // seconds inside that stretch when the board ran but had no clock
};

inline bool realTime(uint32_t t) { return t >= REAL_TIME; }
inline uint32_t secondsOff(const Cut &c) { return c.to - c.from - c.on; }

// Call this once, at the moment the board learns the time after a start.
//   lastAlive  the last time saved before this start, 0 when there is none
//   now        the time now
//   up         seconds this start has been running
//   blind      seconds earlier starts ran without ever learning the time
// It returns true and fills in the cut when the power was off for SHORT_GAP or longer.
inline bool cutAfterStart(uint32_t lastAlive, uint32_t now, uint32_t up, uint32_t blind, Cut &cut) {
  if (!realTime(lastAlive) || !realTime(now) || up > now) return false;
  const uint32_t started = now - up;
  if (started <= lastAlive) return false;        // the clock went backwards: write nothing down
  const uint32_t gap = started - lastAlive;
  const uint32_t on = blind < gap ? blind : gap;
  if (gap - on < SHORT_GAP) return false;
  cut.from = lastAlive;
  cut.to = started;
  cut.on = on;
  return true;
}

// May a phone set the clock? Not to a time before our last note: that phone's clock is wrong.
inline bool phoneTimeOk(uint32_t t, uint32_t lastAlive) {
  return realTime(t) && (!realTime(lastAlive) || t + PHONE_SLACK >= lastAlive);
}

// The list of cuts, oldest first. When it is full, the oldest one goes.
struct Log {
  Cut cuts[MAX_CUTS];
  int count = 0;

  void add(const Cut &c) {
    if (count == MAX_CUTS) {
      memmove(cuts, cuts + 1, sizeof(Cut) * (MAX_CUTS - 1));
      count--;
    }
    cuts[count++] = c;
  }

  // Read the list back from the bytes kept in flash. Anything that makes no sense is left out.
  void load(const uint8_t *bytes, size_t n) {
    count = 0;
    for (size_t i = 0; i + sizeof(Cut) <= n && count < MAX_CUTS; i += sizeof(Cut)) {
      Cut c;
      memcpy(&c, bytes + i, sizeof c);
      if (realTime(c.from) && c.to > c.from && c.on <= c.to - c.from) cuts[count++] = c;
    }
  }
  size_t bytes() const { return sizeof(Cut) * count; }
};

}  // namespace powerlog
