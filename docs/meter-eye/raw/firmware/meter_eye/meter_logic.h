// The rules of Meter Eye, with no Arduino in them, so a computer can check them. See test/test_meter.cpp
//
// An electricity meter has a small light that blinks a fixed number of times for each unit (kWh) that passes.
// The number is printed next to it, for example "1600 imp/kWh". Count the blinks and you know the units.
// Time two blinks and you know the power right now.
#pragma once
#include <stdint.h>
#include <string.h>

// The two steps that run inside the interrupt are built into it, so they sit in the same memory as the interrupt.
#if defined(__GNUC__)
#define METER_INSIDE inline __attribute__((always_inline))
#else
#define METER_INSIDE inline
#endif

namespace metereye {

const uint32_t MAX_WATTS = 25000;        // more than a home draws. Blinks that come faster than this are not the meter's
const uint32_t MERGE_DARK_US = 15000;    // dark for less than this, in the middle of light, is flicker and not an end
const uint32_t MIN_LIGHT_US = 1500;      // a blink of the meter lasts longer than this
const uint32_t MAX_LIGHT_US = 500000;    // and shorter than this
const uint32_t FORGET_US = 1800000000;   // after half an hour with no blink, the next one has no "blink before it"
const uint32_t QUIET_US = 600000000;     // after ten minutes with no blink, the power counts as 0
const uint32_t IMP_MIN = 100, IMP_MAX = 20000;

// The shortest time between two blinks that we believe, in millionths of a second.
// One blink is 3,600,000 / imp watt-seconds, so at MAX_WATTS they are this far apart.
inline uint32_t minGapUs(uint32_t imp) {
  if (imp < 1) imp = 1;
  return (uint32_t)(3600000000000ULL / ((uint64_t)imp * MAX_WATTS));
}

// Turns light and dark into blinks. The sensor is a small board with a comparator: its output flips many times
// while the light rises and falls, and a lamp near it makes it flip a hundred times a second. So a blink is:
// light, with no dark longer than 15 ms inside it, that lasts between 1.5 ms and half a second,
// and that begins no sooner after the last blink than a home could make it.
struct Eye {
  uint32_t minGap = 90000;       // from the number on the meter, see minGapUs
  uint32_t blinks = 0;           // counted
  uint32_t thrown = 0;           // light that was not a blink of the meter
  uint32_t lastUs = 0;           // when the last counted blink began
  uint32_t gapUs = 0;            // from the blink before it to that one. 0: not known
  bool any = false;              // lastUs means something
  bool light = false;            // what the sensor sees now
  bool inBlink = false;          // light has begun and has not ended for good
  bool tooLong = false;          // this light has gone on for longer than a blink can
  bool stuck = false;            // the sensor sees light all the time
  bool quiet = false;            // ten minutes have passed with no blink
  uint32_t beginUs = 0, darkUs = 0, markUs = 0;

  void start(bool lightNow, uint32_t us) {
    light = lightNow; inBlink = lightNow; tooLong = false; stuck = false; quiet = false;
    beginUs = darkUs = markUs = us;
  }

  // Call on every change of the sensor, with what it sees after the change.
  METER_INSIDE void edge(bool lightNow, uint32_t us) {
    if (lightNow == light) return;               // two changes so close together that we saw neither
    light = lightNow;
    if (!lightNow) { darkUs = us; return; }      // whether this is the end shows later
    if (inBlink && (uint32_t)(us - darkUs) >= MERGE_DARK_US) close();
    if (!inBlink) { inBlink = true; tooLong = false; beginUs = us; }
  }

  // Call often, from the main loop. It ends a blink once it has been dark long enough, and it keeps the
  // clock from running round: the time is 32 bits of millionths of a second, which is 71 minutes.
  void idle(uint32_t us) {
    if (inBlink && !light && (uint32_t)(us - darkUs) >= MERGE_DARK_US) close();
    if (inBlink && light && (uint32_t)(us - beginUs) > MAX_LIGHT_US) tooLong = true;
    if (inBlink && light && (uint32_t)(us - beginUs) > 2000000) stuck = true;
    if (any && (uint32_t)(us - lastUs) > FORGET_US) { any = false; gapUs = 0; }
    if (!quiet && (uint32_t)(us - markUs) > QUIET_US) quiet = true;
  }

  // The power right now, in watts, from the time between the last two blinks. While no blink comes, the power
  // can only be lower than one blink in the time waited so far. After ten minutes with no blink it is 0.
  // Returns -1 when it cannot say yet.
  int32_t watts(uint32_t imp, uint32_t us) const {
    if (quiet) return 0;
    if (!any || !gapUs) return -1;
    if (imp < 1) imp = 1;
    const uint32_t since = us - lastUs, t = since > gapUs ? since : gapUs;
    const uint64_t w = 3600000000000ULL / ((uint64_t)imp * t);
    return w > 999999 ? 999999 : (int32_t)w;
  }
  // Seconds since the last blink, or -1.
  int32_t ago(uint32_t us) const { return any ? (int32_t)((uint32_t)(us - lastUs) / 1000000) : -1; }

 private:
  METER_INSIDE void close() {
    const uint32_t width = darkUs - beginUs;
    inBlink = false;
    stuck = false;
    if (tooLong || width < MIN_LIGHT_US || width > MAX_LIGHT_US || (any && (uint32_t)(beginUs - lastUs) < minGap)) {
      thrown++;
      tooLong = false;
      return;
    }
    gapUs = any ? beginUs - lastUs : 0;
    lastUs = markUs = beginUs;
    any = true;
    quiet = false;
    blinks++;
  }
};

// Year * 12 + month (0 for January), from days since 1 January 1970.
inline uint32_t monthOf(uint32_t days) {
  const uint32_t z = days + 719468;
  const uint32_t era = z / 146097, doe = z - era * 146097;
  const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const uint32_t mp = (5 * doy + 2) / 153;
  const uint32_t m = mp < 10 ? mp + 2 : mp - 10;             // 0 is January
  return (yoe + era * 400 + (m <= 1 ? 1 : 0)) * 12 + m;
}

// Money typed on the page, "125" or "125.5" or "125.50", as hundredths. -1 when it is not an amount.
inline int32_t toHundredths(const char *s) {
  while (*s == ' ') s++;
  if (!*s) return -1;
  int64_t whole = 0;
  int digits = 0;
  for (; *s >= '0' && *s <= '9'; s++, digits++) {
    whole = whole * 10 + (*s - '0');
    if (whole > 9999999) return -1;
  }
  int32_t part = 0;
  if (*s == '.' || *s == ',') {
    s++;
    int n = 0;
    for (; *s >= '0' && *s <= '9'; s++, n++) {
      if (n >= 2) return -1;
      part = part * 10 + (*s - '0');
    }
    if (n == 0 && digits == 0) return -1;
    if (n == 1) part *= 10;
    digits += n;
  }
  while (*s == ' ') s++;
  if (*s || !digits) return -1;
  return (int32_t)(whole * 100 + part);
}

const uint32_t BOOK_VERSION = 1;
const int HOURS = 24, DAYS = 35, MONTHS = 13;

// Everything the board remembers. It is saved as it is, so it holds only 32-bit numbers.
// The counts are blinks, not units: units = blinks / imp.
struct Book {
  uint32_t version = BOOK_VERSION;
  uint32_t imp = 1600;           // blinks for one unit, as printed on the meter
  uint32_t total = 0;            // every blink since the count began
  uint32_t began = 0;            // when the count began, in seconds since 1970. 0: the clock was not known
  uint32_t hourAt = 0;           // the hour we are in: hours since 1970, in local time. 0: the clock was never known
  uint32_t dayAt = 0;            // the day we are in
  uint32_t monthAt = 0;          // the month we are in, as year * 12 + month
  uint32_t firstDay = 0;         // the day the count began. It is not a whole day
  uint32_t loose = 0;            // blinks from before the clock was known
  uint32_t hours[HOURS] = {0};   // hours[hourAt % 24] is this hour
  uint32_t days[DAYS] = {0};
  uint32_t months[MONTHS] = {0};
  uint32_t price = 0;            // of one unit, in hundredths. 0: not set
  uint32_t warn = 0;             // warn when less than this is left, in hundredths
  uint32_t hasBalance = 0;
  int32_t balance = 0;           // what the meter showed when you typed it, in hundredths
  uint32_t balanceTotal = 0;     // `total` at that moment
  uint32_t balanceWhen = 0;

  // Moves on to the hour, the day and the month of `local`: seconds since 1970 in local time. A clock that
  // jumps back changes nothing: the counts stay where they are until the time has caught up.
  void roll(uint32_t local) {
    const uint32_t h = local / 3600, d = local / 86400, m = monthOf(d);
    if (!hourAt) {                               // the clock is known for the first time
      hourAt = h; dayAt = d; monthAt = m; firstDay = d;
      hours[h % HOURS] += loose; days[d % DAYS] += loose; months[m % MONTHS] += loose;
      loose = 0;
      return;
    }
    step(hourAt, h, hours, HOURS);
    step(dayAt, d, days, DAYS);
    step(monthAt, m, months, MONTHS);
  }
  void add(uint32_t n) {
    total += n;
    if (!hourAt) { loose += n; return; }
    hours[hourAt % HOURS] += n; days[dayAt % DAYS] += n; months[monthAt % MONTHS] += n;
  }

  // i = 0 is the oldest one shown, the last is the present one.
  uint32_t hourBack(int back) const { return back < HOURS && hourAt >= (uint32_t)back ? hours[(hourAt - back) % HOURS] : 0; }
  uint32_t dayBack(int back) const { return back < DAYS && dayAt >= (uint32_t)back ? days[(dayAt - back) % DAYS] : 0; }
  uint32_t monthBack(int back) const { return back < MONTHS && monthAt >= (uint32_t)back ? months[(monthAt - back) % MONTHS] : 0; }
  uint32_t today() const { return hourAt ? dayBack(0) : loose; }

  // Blinks in a day, from the whole days of the last week. 0 until one whole day has been counted.
  uint32_t perDay() const {
    uint64_t sum = 0;
    uint32_t n = 0;
    for (int back = 1; back <= 7; back++) {
      if (!hourAt || dayAt < (uint32_t)back || dayAt - back <= firstDay) break;
      sum += dayBack(back);
      n++;
    }
    return n ? (uint32_t)(sum / n) : 0;
  }

  void setBalance(int32_t hundredths, uint32_t now) {
    hasBalance = 1; balance = hundredths; balanceTotal = total; balanceWhen = now;
  }
  // What is left of the money, in hundredths. It can be below zero: then the meter lends you power, or has cut it.
  int32_t left() const {
    if (!hasBalance) return 0;
    if (imp < 1) return balance;
    const int64_t used = (int64_t)(total - balanceTotal) * price / imp;
    const int64_t l = (int64_t)balance - used;
    return l < -99999999 ? -99999999 : (int32_t)l;
  }
  bool low() const { return hasBalance && price && left() < (int32_t)warn; }
  // Days until the money is used up, times ten. -1 when it cannot say.
  int32_t daysLeft10() const {
    const uint32_t p = perDay();
    if (!hasBalance || !price || !p) return -1;
    const int32_t l = left();
    if (l <= 0) return 0;
    const uint64_t d = (uint64_t)l * imp * 10 / ((uint64_t)p * price);
    return d > 99999 ? 99999 : (int32_t)d;
  }

  // Starts the count again. The number of the meter, the price and the warning stay.
  void clear() {
    const uint32_t i = imp, p = price, w = warn;
    *this = Book();
    imp = i; price = p; warn = w;
  }
  bool sound() const { return version == BOOK_VERSION && imp >= IMP_MIN && imp <= IMP_MAX; }

 private:
  static void step(uint32_t &at, uint32_t to, uint32_t *slots, int n) {
    if (to <= at) return;
    if (to - at >= (uint32_t)n) {
      memset(slots, 0, sizeof(uint32_t) * n);
      at = to;
      return;
    }
    while (at < to) { at++; slots[at % n] = 0; }
  }
};

}
