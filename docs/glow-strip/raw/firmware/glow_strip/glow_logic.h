// The rules of Glow Strip, with nothing in them that needs a board: what every light shows at a
// moment, how much power that takes, the wake-up light, and the pulses that go down the wire.
// test/test_glow.cpp runs them on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace glow {

const int LEDS_MOST = 300;
enum Mode : uint8_t { STEADY = 0, COLOURS = 1, CANDLE = 2, BREATHE = 3, MODES = 4 };

struct Look {
  uint8_t on = 0;
  uint8_t mode = STEADY;
  uint8_t r = 255, g = 147, b = 41;      // a warm white
  uint8_t bright = 40;                   // 1 to 100
};

// ---------------------------------------------------------------- colour
// One channel of one light. "level" is the brightness, 0 to 10000. The eye does not see light in even
// steps, so the brightness you pick is squared before it gets here: 50 on the slider is a quarter of the power.
static inline uint8_t part(uint8_t c, uint32_t level) { return (uint8_t)((uint32_t)c * level / 10000); }
static inline uint32_t levelOf(uint32_t bright, uint32_t factor) { return bright * bright * factor / 100; }      // bright 0..100, factor 0..100

static inline void paint(uint8_t *px, uint8_t r, uint8_t g, uint8_t b, uint32_t level) {
  px[0] = part(r, level); px[1] = part(g, level); px[2] = part(b, level);
  if (level && (r | g | b) && !(px[0] | px[1] | px[2])) px[r >= g && r >= b ? 0 : g >= b ? 1 : 2] = 1;          // the faintest step is still light
}

// The colours of the rainbow in a ring, 0 to 1529.
static inline void wheel(uint32_t h, uint8_t &r, uint8_t &g, uint8_t &b) {
  h %= 1530;
  const uint8_t x = (uint8_t)(h % 255);
  switch (h / 255) {
    case 0: r = 255; g = x; b = 0; break;
    case 1: r = (uint8_t)(255 - x); g = 255; b = 0; break;
    case 2: r = 0; g = 255; b = x; break;
    case 3: r = 0; g = (uint8_t)(255 - x); b = 255; break;
    case 4: r = x; g = 0; b = 255; break;
    default: r = 255; g = 0; b = (uint8_t)(255 - x); break;
  }
}

static inline uint32_t noise(uint32_t a, uint32_t b) {
  uint32_t x = a * 2654435761u ^ b * 40503u;
  x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
  return x & 255;
}

// What every light shows at "ms". rgb gets three bytes for each light. "factor" dims everything, 0 to 100: the sleep timer uses it.
static inline void render(const Look &look, uint64_t ms, int count, uint8_t *rgb, uint32_t factor = 100) {
  if (!look.on || !factor) { memset(rgb, 0, (size_t)count * 3); return; }
  const uint32_t bright = look.bright < 1 ? 1 : look.bright > 100 ? 100 : look.bright;
  for (int i = 0; i < count; i++) {
    uint8_t r = look.r, g = look.g, b = look.b;
    uint32_t f = factor;
    if (look.mode == COLOURS) wheel((uint32_t)(ms / 40) + (uint32_t)i * 6, r, g, b);                // once round in a minute, and a soft change along the strip
    else if (look.mode == CANDLE) {                                                                // groups of three lights flicker, each in its own way
      const uint32_t step = (uint32_t)(ms / 90), into = (uint32_t)(ms % 90), group = (uint32_t)i / 3;
      const uint32_t n = (noise(group, step) * (90 - into) + noise(group, step + 1) * into) / 90;
      f = factor * (55 + 45 * n / 255) / 100;
    } else if (look.mode == BREATHE) {                                                             // up and down once in six seconds
      const uint32_t phase = (uint32_t)(ms % 6000), up = phase < 3000 ? phase : 6000 - phase;
      f = factor * (15 + 85 * up / 3000) / 100;
    }
    paint(rgb + i * 3, r, g, b, levelOf(bright, f));
  }
}

// ---------------------------------------------------------------- power
// A light takes about 1 mA when it is dark, and 20 mA more for each of its three colours at full.
static inline uint32_t milliamps(const uint8_t *rgb, int count) {
  uint32_t sum = 0;
  for (int i = 0; i < count * 3; i++) sum += rgb[i];
  return (uint32_t)count + sum * 20 / 255;
}

// Dims all lights by the same part until the strip stays under "most" milliamps. Gives the percent that is left: 100 means nothing was dimmed.
static inline int limit(uint8_t *rgb, int count, uint32_t most) {
  uint32_t sum = 0;
  for (int i = 0; i < count * 3; i++) sum += rgb[i];
  if (!sum || (uint32_t)count + sum * 20 / 255 <= most) return 100;
  const uint32_t room = most > (uint32_t)count ? most - (uint32_t)count : 0;          // what is left for the light itself
  const uint32_t keep = (uint32_t)((uint64_t)room * 255 * 1000 / ((uint64_t)sum * 20));   // in thousandths
  for (int i = 0; i < count * 3; i++) rgb[i] = (uint8_t)((uint32_t)rgb[i] * keep / 1000);
  return (int)(keep / 10);
}

// ---------------------------------------------------------------- the wake-up light
struct Wake {
  uint8_t enabled = 0;
  uint8_t days = 0x7F;                   // bit 0 is Monday
  uint16_t minute = 390;                 // 06:30
  uint8_t lead = 20;                     // it starts this many minutes before, 1 to 60
};
const uint32_t WAKE_STAYS_S = 30 * 60, WEEK_S = 7 * 86400;

// Seconds since Monday 00:00 in local time, from the seconds since 1970 and the time zone.
static inline uint32_t weekSecond(int64_t unixSeconds, long zoneMinutes) {
  int64_t local = unixSeconds + (int64_t)zoneMinutes * 60 + 3 * 86400;       // the first day of 1970 was a Thursday
  local %= WEEK_S;
  return (uint32_t)(local < 0 ? local + WEEK_S : local);
}

// How far the morning has come, 0 to 1000, or -1 when the wake-up light has nothing to do right now.
static inline int wakeLevel(const Wake &w, uint32_t week) {
  if (!w.enabled || w.minute >= 1440) return -1;
  const uint32_t lead = (uint32_t)(w.lead < 1 ? 1 : w.lead > 60 ? 60 : w.lead) * 60;
  int best = -1;
  for (int day = 0; day < 7; day++) {
    if (!(w.days >> day & 1)) continue;
    const uint32_t begins = ((uint32_t)day * 86400 + (uint32_t)w.minute * 60 + WEEK_S - lead) % WEEK_S;
    const uint32_t into = (week + WEEK_S - begins) % WEEK_S;
    const int level = into < lead ? (int)(into * 1000 / lead) : into < lead + WAKE_STAYS_S ? 1000 : -1;
    if (level > best) best = level;
  }
  return best;
}

// The morning light: from a faint deep red to a full warm white.
static inline void renderWake(int level, int count, uint8_t *rgb) {
  const uint32_t l = (uint32_t)(level < 0 ? 0 : level > 1000 ? 1000 : level);
  const uint8_t g = (uint8_t)(30 + 130 * l / 1000), b = (uint8_t)(70 * l / 1000);
  const uint32_t bright = 100 + 9900 * l / 1000 * l / 1000;                  // slow at first
  for (int i = 0; i < count; i++) paint(rgb + i * 3, 255, g, b, bright);
}

// The sleep timer: full until the last minute, then down to nothing. 0 means: switch off now.
static inline uint32_t sleepFactor(uint64_t now, uint64_t until) {
  if (!until) return 100;
  if (now >= until) return 0;
  const uint64_t left = until - now;
  return left >= 60000 ? 100 : (uint32_t)(left / 600) + 1 > 100 ? 100 : (uint32_t)(left / 600) + 1;
}

// ---------------------------------------------------------------- the wire
// A WS2812B light reads 24 bits: green, red, blue, the highest bit first. A bit is a pulse: short
// high and long low is 0, long high and short low is 1. One tick here is 25 billionths of a second.
struct Pulse { uint16_t high, low; };
const uint16_t ZERO_HIGH = 16, ZERO_LOW = 34, ONE_HIGH = 32, ONE_LOW = 18;      // 0.40 + 0.85 and 0.80 + 0.45 millionths of a second

static inline size_t pulses(const uint8_t *rgb, int count, Pulse *out) {
  size_t n = 0;
  for (int i = 0; i < count; i++) {
    const uint8_t order[3] = {rgb[i * 3 + 1], rgb[i * 3], rgb[i * 3 + 2]};
    for (uint8_t byte : order)
      for (int bit = 7; bit >= 0; bit--) out[n++] = byte >> bit & 1 ? Pulse{ONE_HIGH, ONE_LOW} : Pulse{ZERO_HIGH, ZERO_LOW};
  }
  return n;
}

// ---------------------------------------------------------------- what people type
static inline int hexDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

// "ff8800" or "#ff8800".
static inline bool readColour(const char *t, uint8_t &r, uint8_t &g, uint8_t &b) {
  if (!t) return false;
  if (*t == '#') t++;
  int v[6];
  for (int i = 0; i < 6; i++)
    if ((v[i] = hexDigit(t[i])) < 0) return false;
  if (t[6]) return false;
  r = (uint8_t)(v[0] * 16 + v[1]); g = (uint8_t)(v[2] * 16 + v[3]); b = (uint8_t)(v[4] * 16 + v[5]);
  return true;
}

// "6:30" or "06:30" to 390. -1 when it is not a time.
static inline long readTime(const char *t) {
  if (!t) return -1;
  int h = 0, i = 0, digits = 0;
  for (; t[i] >= '0' && t[i] <= '9' && digits < 3; i++, digits++) h = h * 10 + (t[i] - '0');
  if (digits < 1 || digits > 2 || t[i] != ':') return -1;
  i++;
  if (!(t[i] >= '0' && t[i] <= '9' && t[i + 1] >= '0' && t[i + 1] <= '9') || t[i + 2]) return -1;
  const int m = (t[i] - '0') * 10 + (t[i + 1] - '0');
  return h < 24 && m < 60 ? h * 60 + m : -1;
}

// A whole number with nothing after it, inside the limits. -1 otherwise.
static inline long readNumber(const char *t, long low, long high) {
  if (!t || !*t) return -1;
  long v = 0;
  for (int i = 0; t[i]; i++) {
    if (t[i] < '0' || t[i] > '9' || i > 6) return -1;
    v = v * 10 + (t[i] - '0');
  }
  return v >= low && v <= high ? v : -1;
}

// Hours east of Greenwich to minutes: "6", "5.5", "-3", "5.75".
static inline bool readZone(const char *t, long &minutes) {
  if (!t || !*t) return false;
  int i = 0;
  long sign = 1, whole = 0, partOf = 0;
  if (t[i] == '+') i++;
  else if (t[i] == '-') { sign = -1; i++; }
  int digits = 0;
  for (; t[i] >= '0' && t[i] <= '9'; i++, digits++) { whole = whole * 10 + (t[i] - '0'); if (whole > 99) return false; }
  if (!digits) return false;
  if (t[i] == '.') {
    i++;
    if (t[i] == '5' && !t[i + 1]) partOf = 30;
    else if (t[i] == '7' && t[i + 1] == '5' && !t[i + 2]) partOf = 45;
    else if (t[i] == '2' && t[i + 1] == '5' && !t[i + 2]) partOf = 15;
    else if (t[i] == '0' && !t[i + 1]) partOf = 0;
    else return false;
  } else if (t[i]) return false;
  const long m = sign * (whole * 60 + partOf);
  if (m < -720 || m > 840) return false;
  minutes = m;
  return true;
}

}  // namespace glow
