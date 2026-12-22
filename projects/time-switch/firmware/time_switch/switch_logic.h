// The rules of Time Switch, with nothing in them that needs a board: the list of times, what the
// switch should be at any minute of the week, and what a press by hand does.
// test/test_switch.cpp runs them on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

namespace timesw {

const int MAX_RULES = 10;
const int DAY = 1440, WEEK = 7 * DAY;
const uint8_t EVERY_DAY = 0x7f;             // bit 0 is Monday, bit 6 is Sunday

struct Rule {
  uint16_t minute;                          // of the day, 0 to 1439
  uint8_t days;
  bool on;
};

struct Plan {
  Rule r[MAX_RULES];
  uint8_t n = 0;
};

// Adds a time. False when the list is full, a value is out of range, or the same time is there already.
static inline bool addRule(Plan &p, long minute, long days, bool on) {
  if (p.n >= MAX_RULES || minute < 0 || minute >= DAY || days < 1 || days > EVERY_DAY) return false;
  for (int i = 0; i < p.n; i++)
    if (p.r[i].minute == minute && (p.r[i].days & days)) return false;      // two orders for one minute of one day
  p.r[p.n++] = {(uint16_t)minute, (uint8_t)days, on};
  return true;
}

static inline bool removeRule(Plan &p, long i) {
  if (i < 0 || i >= p.n) return false;
  memmove(p.r + i, p.r + i + 1, sizeof(Rule) * (p.n - i - 1));
  p.n--;
  return true;
}

// A plan that was read from storage: is every part of it something addRule would have taken?
static inline bool sound(const Plan &p) {
  if (p.n > MAX_RULES) return false;
  Plan q;
  for (int i = 0; i < p.n; i++)
    if (!addRule(q, p.r[i].minute, p.r[i].days, p.r[i].on)) return false;
  return true;
}

// The newest time at or before this minute of the week (0 is Monday 00:00). Gives how many minutes ago
// it was, 0 to 10079, and what it ordered. False when the list is empty.
static inline bool latest(const Plan &p, long weekMinute, long &ago, bool &on) {
  bool found = false;
  for (int i = 0; i < p.n; i++)
    for (int d = 0; d < 7; d++) {
      if (!(p.r[i].days >> d & 1)) continue;
      long back = (weekMinute - (d * DAY + p.r[i].minute)) % WEEK;
      if (back < 0) back += WEEK;
      if (!found || back < ago) { ago = back; on = p.r[i].on; found = true; }
    }
  return found;
}

// The next time after this minute. Gives in how many minutes, 1 to 10080, and what it will order.
static inline bool coming(const Plan &p, long weekMinute, long &in, bool &on) {
  bool found = false;
  for (int i = 0; i < p.n; i++)
    for (int d = 0; d < 7; d++) {
      if (!(p.r[i].days >> d & 1)) continue;
      long ahead = (d * DAY + p.r[i].minute - weekMinute) % WEEK;
      if (ahead <= 0) ahead += WEEK;
      if (!found || ahead < in) { in = ahead; on = p.r[i].on; found = true; }
    }
  return found;
}

// The switch itself. "minute" counts all minutes since 1970 in local time, and -1 means the clock is not set.
struct Switch {
  bool on = false;
  bool byHand = false;
  long fired = -1;             // the minute of the last time that was carried out
  long offAt = -1;             // "on for a while": the minute it ends, or -1

  // 1 January 1970 was a Thursday. Monday 00:00 is minute 0 of the week.
  static long weekMinute(long minute) { return ((minute + 3 * DAY) % WEEK + WEEK) % WEEK; }

  // Call it a few times a minute.
  void tick(const Plan &p, long minute) {
    if (minute < 0) return;                                  // no clock: it stays as it is
    if (offAt >= 0 && minute >= offAt) { on = false; byHand = false; offAt = -1; }
    long ago;
    bool order;
    if (!latest(p, weekMinute(minute), ago, order)) { fired = -1; return; }
    const long at = minute - ago;
    if (at == fired) return;                                 // carried out already; a press by hand may stand
    fired = at;
    on = order;
    byHand = false;
    offAt = -1;
  }

  // A press by hand stands until the next time in the list.
  void set(bool want) { on = want; byHand = true; offAt = -1; }

  // On now, and off again by itself. False without a clock, or for a time out of range.
  bool onFor(long minute, long minutes) {
    if (minute < 0 || minutes < 1 || minutes > 720) return false;
    on = true; byHand = true; offAt = minute + minutes;
    return true;
  }
};

// "18:30" to 1110. -1 when it is not a time.
static inline long readTime(const char *t) {
  if (!t) return -1;
  int h = 0, m = 0, i = 0, digits = 0;
  for (; t[i] >= '0' && t[i] <= '9' && digits < 3; i++, digits++) h = h * 10 + (t[i] - '0');
  if (digits < 1 || digits > 2 || t[i] != ':') return -1;
  i++;
  if (!(t[i] >= '0' && t[i] <= '9' && t[i + 1] >= '0' && t[i + 1] <= '9') || t[i + 2]) return -1;
  m = (t[i] - '0') * 10 + (t[i + 1] - '0');
  return h < 24 && m < 60 ? h * 60 + m : -1;
}

// The zone as hours east of Greenwich: "6", "+5.5", "-3". Gives minutes. False when it is not one.
static inline bool readZone(const char *t, long &minutes) {
  if (!t || !*t) return false;
  int i = 0;
  long sign = 1, whole = 0, part = 0;
  if (t[i] == '+') i++;
  else if (t[i] == '-') { sign = -1; i++; }
  int digits = 0;
  for (; t[i] >= '0' && t[i] <= '9'; i++, digits++) { whole = whole * 10 + (t[i] - '0'); if (whole > 99) return false; }
  if (!digits) return false;
  if (t[i] == '.') {
    i++;
    if (t[i] == '5' && !t[i + 1]) part = 30;
    else if (t[i] == '7' && t[i + 1] == '5' && !t[i + 2]) part = 45;
    else if (t[i] == '2' && t[i + 1] == '5' && !t[i + 2]) part = 15;
    else if (t[i] == '0' && !t[i + 1]) part = 0;
    else return false;
  } else if (t[i]) return false;
  const long total = sign * (whole * 60 + part);
  if (total < -720 || total > 840) return false;
  minutes = total;
  return true;
}

}  // namespace timesw
