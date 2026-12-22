// When is something "down", and when exactly was that?
// No Arduino code in here, so the same file runs in the test on a computer.
//
// A thing is checked every so often. Two failed checks in a row start an outage, and the outage
// began at the first of them. One good check ends it. The board measures with its own stopwatch
// (seconds since it started) and turns that into clock time as soon as it knows the time.
#pragma once
#include <stdint.h>
#include <string.h>

namespace downlog {

const uint32_t REAL_TIME = 1700000000;   // any clock before November 2023 is not set yet
const int MAX_OUTAGES = 200;             // the oldest is dropped when the list is full
const int MAX_WAITING = 8;               // outages that ended before the clock was known
const int START_AFTER = 2;               // failed checks in a row that make an outage

struct Outage { uint32_t from, to, what; };      // clock time in seconds. "what" says which thing, or why
struct Ended { uint32_t fromUp, toUp, what; };   // the same, on the board's stopwatch

struct Track {
  uint8_t fails = 0;
  bool down = false;
  uint32_t firstFail = 0, what = 0;

  // One check at stopwatch time `up`. `reason` is kept from the first failed check.
  // Returns true when an outage has just ended, and fills `e`.
  bool check(bool ok, uint32_t up, uint32_t reason, Ended &e) {
    if (ok) {
      const bool was = down;
      if (was) { e.fromUp = firstFail; e.toUp = up; e.what = what; }
      fails = 0;
      down = false;
      return was;
    }
    if (fails == 0) { firstFail = up; what = reason; }
    if (fails < 250) fails++;
    if (fails >= START_AFTER) down = true;
    return false;
  }
  uint32_t downFor(uint32_t up) const { return down ? up - firstFail : 0; }
};

struct Log {
  Outage list[MAX_OUTAGES];
  int count = 0;
  Ended wait[MAX_WAITING];
  int waiting = 0;

  void add(const Outage &o) {
    if (count == MAX_OUTAGES) { memmove(list, list + 1, sizeof(Outage) * (MAX_OUTAGES - 1)); count--; }
    list[count++] = o;
  }
  static Outage toClock(const Ended &e, uint32_t up, uint32_t now) {
    Outage o;
    o.to = now - (up - e.toUp);
    o.from = o.to - (e.toUp - e.fromUp);
    o.what = e.what;
    return o;
  }
  // An outage has ended. `now` is the clock time, or 0 when the board does not know it yet.
  // Returns true when it went into the list, false when it has to wait for the clock.
  bool ended(const Ended &e, uint32_t up, uint32_t now) {
    if (now >= REAL_TIME) { add(toClock(e, up, now)); return true; }
    if (waiting == MAX_WAITING) { memmove(wait, wait + 1, sizeof(Ended) * (MAX_WAITING - 1)); waiting--; }
    wait[waiting++] = e;
    return false;
  }
  // The board has learned the time. Returns how many waiting outages went into the list.
  int clockKnown(uint32_t up, uint32_t now) {
    if (now < REAL_TIME) return 0;
    const int n = waiting;
    for (int i = 0; i < n; i++) add(toClock(wait[i], up, now));
    waiting = 0;
    return n;
  }
  // Fills the list from saved bytes. Anything that does not look like a list is ignored.
  void load(const void *bytes, size_t length) {
    count = 0;
    if (!bytes || length % sizeof(Outage) || length > sizeof list) return;
    memcpy(list, bytes, length);
    count = (int)(length / sizeof(Outage));
    for (int i = 0; i < count; i++) if (list[i].from < REAL_TIME || list[i].to < list[i].from) { count = 0; return; }
  }
  size_t bytes() const { return (size_t)count * sizeof(Outage); }
};

}  // namespace downlog
