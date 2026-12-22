// The rules of Wire Scope, with nothing in them that needs a board: what a capture is, measuring it,
// reading serial text out of it, and writing it as a file for other programs.
// test/test_scope.cpp runs them on a computer.
//
// A capture is not a long row of samples. It keeps the levels at the start, and then only the moments
// when a wire changed. A quiet wire takes no room, so a long capture fits in the board.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace scope {

const int CHANNELS = 8;
const uint32_t MAX_CHANGES = 12000;
const uint32_t RATES[] = {1000000, 500000, 200000, 100000, 50000, 20000, 10000, 5000, 2000, 1000};
const uint32_t QUIET_FROM = 200000;      // from this rate up, the board stops everything else while it samples
const uint32_t QUIET_MS = 200, LONG_MS = 10000;

static inline bool rateOk(uint32_t hz) {
  for (uint32_t r : RATES)
    if (r == hz) return true;
  return false;
}
// The longest capture at a rate, in milliseconds. A fast one is short, because the board may not stop its other work for long.
static inline uint32_t longestMs(uint32_t hz) { return hz >= QUIET_FROM ? QUIET_MS : LONG_MS; }
static inline uint32_t samplesFor(uint32_t hz, uint32_t ms) { return (uint32_t)((uint64_t)hz * ms / 1000); }

// The eight pins sit in one 32-bit word of the chip: GPIO 16 to 19, 21 to 23, and 4. This packs them
// into one byte: bit 0 is channel 1.
static inline uint8_t pack(uint32_t in) { return (uint8_t)(((in >> 16) & 0x0F) | ((in >> 17) & 0x70) | ((in << 3) & 0x80)); }
const uint8_t GPIO_OF[CHANNELS] = {16, 17, 18, 19, 21, 22, 23, 4};

struct Capture {
  uint32_t rate = 0;          // samples a second
  uint32_t samples = 0;       // how many samples the capture is long
  uint8_t mask = 0xFF;        // the channels that were looked at
  uint8_t first = 0;          // the levels at sample 0
  bool full = false;          // it stopped early, because there was no room for more changes
  uint32_t count = 0;         // how many changes
  uint32_t *t = nullptr;      // the sample at which change i happened, rising
  uint8_t *v = nullptr;       // the levels from then on

  void begin(uint32_t hz, uint8_t channels, uint8_t levels) { rate = hz; mask = channels; first = levels & channels; samples = 1; full = false; count = 0; }
  // One more sample. False when there is no room left: the capture ends here.
  inline bool sample(uint32_t index, uint8_t levels) {
    const uint8_t last = count ? v[count - 1] : first;
    if (levels != last) {
      if (count == MAX_CHANGES) { full = true; return false; }
      t[count] = index;
      v[count] = levels;
      count++;
    }
    samples = index + 1;
    return true;
  }
  // The levels at a sample.
  uint8_t at(uint32_t index) const {
    uint32_t lo = 0, hi = count;                       // the number of changes at or before index
    while (lo < hi) { const uint32_t mid = (lo + hi) / 2; if (t[mid] <= index) lo = mid + 1; else hi = mid; }
    return lo ? v[lo - 1] : first;
  }
};

// ---------------------------------------------------------------- measuring one channel
struct Stats {
  uint32_t rises = 0, falls = 0;
  uint32_t high = 0;           // samples at which the wire was high
  uint32_t firstRise = 0, lastRise = 0;
  uint32_t shortest = 0, longest = 0;   // the shortest and the longest time from one rise to the next, in samples
  // Does it tick evenly, like a clock? Then "so many times a second" means something. A text or a button does not.
  bool even() const { return rises >= 3 && longest <= shortest + shortest / 10 + 2; }
  // Hertz times 100, from the first rise to the last. 0 with fewer than two rises.
  uint32_t hz100(uint32_t rate) const { return rises < 2 || lastRise == firstRise ? 0 : (uint32_t)((uint64_t)rate * 100 * (rises - 1) / (lastRise - firstRise)); }
};

static inline Stats measure(const Capture &c, int channel) {
  Stats s;
  const uint8_t bit = (uint8_t)(1 << channel);
  uint8_t level = c.first & bit;
  uint32_t since = 0;
  for (uint32_t i = 0; i < c.count; i++) {
    const uint8_t now = c.v[i] & bit;
    if (now == level) continue;
    if (level) s.high += c.t[i] - since;
    if (now) {
      if (!s.rises) s.firstRise = c.t[i];
      else { const uint32_t gap = c.t[i] - s.lastRise; if (s.rises == 1 || gap < s.shortest) s.shortest = gap; if (gap > s.longest) s.longest = gap; }
      s.lastRise = c.t[i];
      s.rises++;
    } else s.falls++;
    level = now;
    since = c.t[i];
  }
  if (level) s.high += c.samples - since;
  return s;
}

// ---------------------------------------------------------------- reading serial text
// Reads a wire as serial text: 8 bits, no parity, one stop bit, the usual kind. Gives the number of
// bytes. "bad" counts bytes whose stop bit was not there. -1: the capture is too slow for this speed.
// A capture often begins in the middle of a text. Then the first bytes come out wrong, up to the first
// pause on the wire. When that happened, those bytes are left out and "cut" says how many they were.
static inline int serialRead(const Capture &c, int channel, uint32_t baud, uint8_t *out, size_t cap, uint32_t &bad, uint32_t &cut) {
  bad = 0;
  cut = 0;
  if (!baud || c.rate < 3 * baud) return -1;
  const uint8_t bit = (uint8_t)(1 << channel);
  const uint64_t one = ((uint64_t)c.rate << 16) / baud;          // samples in one bit, times 65536
  uint32_t i = 0;                                                // the next change to look at
  uint8_t level = c.first & bit;
  size_t n = 0;
  auto levelAt = [&](uint32_t index) { while (i < c.count && c.t[i] <= index) level = c.v[i++] & bit; return level != 0; };
  uint32_t pos = 0;
  const uint32_t pause = (uint32_t)((one * 10) >> 16);          // this long high between two bytes is a pause
  bool pauseSeen = false;
  while (n < cap) {
    // a byte starts where the wire goes from high to low
    if (!levelAt(pos)) { while (i < c.count && !(c.v[i] & bit)) i++; if (i >= c.count) break; pos = c.t[i]; levelAt(pos); }
    while (i < c.count && (c.v[i] & bit)) i++;
    if (i >= c.count) break;
    const uint32_t start = c.t[i];
    if (n && !pauseSeen && start - pos >= pause) {               // the first pause: was the part before it sound?
      pauseSeen = true;
      if (bad) { cut = (uint32_t)n; n = 0; bad = 0; }
    }
    const uint32_t stop = start + (uint32_t)((one * 19 / 2) >> 16);     // the middle of the stop bit
    if (stop >= c.samples) break;
    uint8_t byte = 0;
    for (int k = 0; k < 8; k++)
      if (levelAt(start + (uint32_t)((one * (2 * k + 3) / 2) >> 16))) byte |= (uint8_t)(1 << k);
    if (!levelAt(stop)) bad++;
    out[n++] = byte;
    pos = stop;
  }
  return (int)n;
}

// ---------------------------------------------------------------- a file other programs can open
// VCD is the plain text format that PulseView, GTKWave and others read. Times are in millionths of a second.
static inline uint32_t microsPerSample(uint32_t rate) { return 1000000 / rate; }

static inline size_t vcdHead(char *out, size_t cap, const Capture &c) {
  size_t n = (size_t)snprintf(out, cap, "$comment Wire Scope, %lu samples a second $end\n$timescale 1 us $end\n$scope module wirescope $end\n", (unsigned long)c.rate);
  for (int ch = 0; ch < CHANNELS && n < cap; ch++)
    if (c.mask & (1 << ch)) n += (size_t)snprintf(out + n, cap - n, "$var wire 1 %c ch%d $end\n", '!' + ch, ch + 1);
  if (n < cap) n += (size_t)snprintf(out + n, cap - n, "$upscope $end\n$enddefinitions $end\n#0\n");
  for (int ch = 0; ch < CHANNELS && n < cap; ch++)
    if (c.mask & (1 << ch)) n += (size_t)snprintf(out + n, cap - n, "%c%c\n", c.first & (1 << ch) ? '1' : '0', '!' + ch);
  return n < cap ? n : 0;
}

// One change: the time, then every wire that is different from before.
static inline size_t vcdStep(char *out, size_t cap, const Capture &c, uint32_t i) {
  const uint8_t before = i ? c.v[i - 1] : c.first, now = c.v[i];
  size_t n = (size_t)snprintf(out, cap, "#%llu\n", (unsigned long long)c.t[i] * microsPerSample(c.rate));
  for (int ch = 0; ch < CHANNELS && n < cap; ch++)
    if ((before ^ now) & (1 << ch)) n += (size_t)snprintf(out + n, cap - n, "%c%c\n", now & (1 << ch) ? '1' : '0', '!' + ch);
  return n < cap ? n : 0;
}

static inline size_t vcdEnd(char *out, size_t cap, const Capture &c) {
  const size_t n = (size_t)snprintf(out, cap, "#%llu\n", (unsigned long long)c.samples * microsPerSample(c.rate));
  return n < cap ? n : 0;
}

}  // namespace scope
