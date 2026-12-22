// The rules of Plant Water, with nothing in them that needs a board: turning a reading of the soil
// sensor into a percentage, and deciding when the pump runs. test/test_water.cpp runs them on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

namespace water {

const int RAW_LOW = 200, RAW_HIGH = 3950;   // outside these the sensor is unplugged or shorted
const int SPREAD = 300;                     // dry and wet have to differ by this much, or the sensor is not set up
const int RISE = 3;                         // points the soil has to gain for a watering to count as "it worked"
const int MISSES = 3;                       // waterings in a row with no gain before it stops
const int KEPT = 12;                        // waterings it remembers

struct Settings {
  uint16_t dryRaw = 2900, wetRaw = 1300;    // the sensor in air, and in a glass of water
  uint8_t below = 35;                       // water when the soil is below this, in percent
  uint8_t seconds = 5;                      // how long the pump runs each time
  uint16_t gapMinutes = 60;                 // the shortest time between two waterings
  uint8_t maxPerDay = 6;                    // never more often than this in 24 hours
  uint16_t soakMinutes = 20;                // how long the water gets to spread before it measures the gain
};

static inline bool calibrated(const Settings &s) { return (int)s.dryRaw - (int)s.wetRaw >= SPREAD && s.wetRaw >= RAW_LOW && s.dryRaw <= RAW_HIGH; }

// 0 is as dry as air, 100 is as wet as water. -1 when the reading cannot be trusted.
static inline int percent(const Settings &s, int raw) {
  if (raw < RAW_LOW || raw > RAW_HIGH || !calibrated(s)) return -1;
  const long p = ((long)s.dryRaw - raw) * 100 / ((long)s.dryRaw - s.wetRaw);
  return p < 0 ? 0 : p > 100 ? 100 : (int)p;
}

// The middle one of the last readings, so that one jump does not start the pump.
struct Median {
  static const int N = 9;
  int v[N];
  int count = 0, next = 0;
  void add(int raw) { v[next] = raw; next = (next + 1) % N; if (count < N) count++; }
  int value() const {
    if (!count) return -1;
    int s[N];
    memcpy(s, v, sizeof(int) * count);
    for (int i = 1; i < count; i++) { const int x = s[i]; int j = i; for (; j && s[j - 1] > x; j--) s[j] = s[j - 1]; s[j] = x; }
    return s[count / 2];
  }
  bool full() const { return count == N; }
};

static inline bool setBelow(Settings &s, long v) { if (v < 5 || v > 90) return false; s.below = (uint8_t)v; return true; }
static inline bool setSeconds(Settings &s, long v) { if (v < 1 || v > 30) return false; s.seconds = (uint8_t)v; return true; }
static inline bool setGap(Settings &s, long v) { if (v < 10 || v > 1440) return false; s.gapMinutes = (uint16_t)v; return true; }
static inline bool setMaxPerDay(Settings &s, long v) { if (v < 1 || v > KEPT) return false; s.maxPerDay = (uint8_t)v; return true; }

enum State : uint8_t { IDLE, PUMPING, SOAKING };
enum Fault : uint8_t { FINE, SENSOR, NO_EFFECT, POWER };
enum Answer : uint8_t { STARTED, PUMP_IS_ON, ENOUGH_TODAY };

struct Watering { uint32_t at; int8_t before; bool byHand; };

struct Brain {
  State state = IDLE;
  Fault fault = FINE;
  uint32_t until = 0;            // PUMPING: the pump stops then. SOAKING: it measures the gain then
  uint8_t misses = 0;
  Watering log[KEPT];            // newest first
  uint8_t logged = 0;
  uint32_t total = 0;
  bool waiting = false;          // after a start: nothing on its own until notBefore
  uint32_t notBefore = 0;

  bool pumpOn() const { return state == PUMPING; }

  int inLastDay(uint32_t now) const {
    int n = 0;
    for (int i = 0; i < logged; i++) n += now - log[i].at < 86400;
    return n;
  }

  // After a start the board cannot know when it last watered. It takes the careful guess: just now.
  void justStarted(const Settings &s, uint32_t now) { waiting = true; notBefore = now + (uint32_t)s.gapMinutes * 60; }

  // The board lost its power while the pump ran, more than once. It waits for a person.
  void powerFault() { fault = POWER; }

  // Seconds until the waiting times allow a watering on its own. 0 when they allow one now.
  uint32_t waitLeft(const Settings &s, uint32_t now) const {
    uint32_t left = 0;
    if (waiting && (int32_t)(notBefore - now) > 0) left = notBefore - now;
    const uint32_t gap = (uint32_t)s.gapMinutes * 60;
    if (logged && now - log[0].at < gap && gap - (now - log[0].at) > left) left = gap - (now - log[0].at);
    return left;
  }

  void start(const Settings &s, uint32_t now, int moisture, bool byHand) {
    memmove(log + 1, log, sizeof(Watering) * (KEPT - 1));
    log[0] = {now, (int8_t)moisture, byHand};
    if (logged < KEPT) logged++;
    total++;
    state = PUMPING;
    until = now + s.seconds;
  }

  // Call it about once a second. "now" is seconds since the board started. "moisture" is 0 to 100, or -1.
  void tick(const Settings &s, uint32_t now, int moisture) {
    if (state == PUMPING) {
      if ((int32_t)(now - until) >= 0) { state = SOAKING; until = now + (uint32_t)s.soakMinutes * 60; }
      return;
    }
    if (state == SOAKING) {
      if ((int32_t)(now - until) < 0) return;
      state = IDLE;
      if (logged && log[0].before >= 0 && moisture >= 0) {      // did the water arrive?
        if (moisture - log[0].before >= RISE) misses = 0;
        else if (++misses >= MISSES) fault = NO_EFFECT;
      }
    }
    if (moisture < 0) { if (fault == FINE) fault = SENSOR; return; }
    if (fault == SENSOR) fault = FINE;
    if (fault == NO_EFFECT || fault == POWER) return;            // it waits for a person
    if (moisture >= s.below) return;
    if (waiting) { if ((int32_t)(now - notBefore) < 0) return; waiting = false; }
    if (logged && now - log[0].at < (uint32_t)s.gapMinutes * 60) return;
    if (inLastDay(now) >= s.maxPerDay) return;
    start(s, now, moisture, false);
  }

  // Someone pressed "Water now". It is allowed in a fault too, so that the pump can be tried.
  Answer byHand(const Settings &s, uint32_t now, int moisture) {
    if (state == PUMPING) return PUMP_IS_ON;
    if (inLastDay(now) >= s.maxPerDay) return ENOUGH_TODAY;
    start(s, now, moisture, true);
    return STARTED;
  }

  // Someone looked, filled the tank or put the tube back, and says: go on.
  void goOn() { misses = 0; if (fault == NO_EFFECT || fault == POWER) fault = FINE; }
};

}  // namespace water
