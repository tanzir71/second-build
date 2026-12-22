// Checks of the rules of Time Switch on a computer:  g++ -std=c++17 test_switch.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include "../firmware/time_switch/switch_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 7;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace timesw;

int main() {
  // times and zones as people type them
  CHECK(readTime("18:30") == 1110 && readTime("0:00") == 0 && readTime("23:59") == 1439 && readTime("7:05") == 425 && readTime("07:05") == 425);
  for (const char *bad : {"", "24:00", "12:60", "12", "12:5", "12:345", "a:10", "12-30", " 12:30", "12:30 ", "123:00", ":30", "1:2a"}) CHECK(readTime(bad) == -1);
  CHECK(readTime(nullptr) == -1);
  long z = 99;
  CHECK(readZone("6", z) && z == 360);
  CHECK(readZone("+5.5", z) && z == 330);
  CHECK(readZone("-3", z) && z == -180);
  CHECK(readZone("5.75", z) && z == 345);
  CHECK(readZone("0", z) && z == 0);
  CHECK(readZone("-9.5", z) && z == -570);
  CHECK(readZone("14", z) && z == 840);
  for (const char *bad : {"", "+", "six", "15", "-13", "5.3", "5.", "5.55", "1e3", "100", "5 "}) { long keep = z; CHECK(!readZone(bad, z) && z == keep); }

  // the list
  Plan p;
  long ago, in;
  bool on;
  CHECK(!latest(p, 0, ago, on) && !coming(p, 0, in, on));
  CHECK(addRule(p, 18 * 60, EVERY_DAY, true) && addRule(p, 23 * 60, EVERY_DAY, false));
  CHECK(!addRule(p, 18 * 60, 1, false));                       // a second order for 18:00 on Monday
  CHECK(!addRule(p, 1440, EVERY_DAY, true) && !addRule(p, -1, EVERY_DAY, true) && !addRule(p, 60, 0, true) && !addRule(p, 60, 128, true));
  CHECK(p.n == 2 && sound(p));
  CHECK(latest(p, 19 * 60, ago, on) && ago == 60 && on);        // Monday 19:00: on since 18:00
  CHECK(latest(p, 23 * 60, ago, on) && ago == 0 && !on);        // at the minute itself
  CHECK(latest(p, 10 * 60, ago, on) && ago == 11 * 60 && !on);  // Monday 10:00: off since Sunday 23:00
  CHECK(coming(p, 10 * 60, in, on) && in == 8 * 60 && on);
  CHECK(coming(p, 18 * 60, in, on) && in == 5 * 60 && !on);     // at 18:00 the next one is 23:00
  CHECK(coming(p, 6 * DAY + 23 * 60 + 30, in, on) && in == 18 * 60 + 30 && on);   // Sunday night into Monday
  CHECK(removeRule(p, 0) && p.n == 1 && !p.r[0].on && !removeRule(p, 1) && !removeRule(p, -1));
  { Plan full; for (int i = 0; i < MAX_RULES; i++) CHECK(addRule(full, i * 60, EVERY_DAY, i % 2)); CHECK(!addRule(full, 900, EVERY_DAY, true)); }
  { Plan bad; bad.n = 2; bad.r[0] = {60, 1, true}; bad.r[1] = {60, 1, false}; CHECK(!sound(bad)); bad.n = 11; CHECK(!sound(bad)); bad.n = 1; bad.r[0] = {2000, 1, true}; CHECK(!sound(bad)); }

  // weekdays only: on at 8:00 Monday to Friday, off at 17:00
  {
    Plan w;
    CHECK(addRule(w, 8 * 60, 0x1f, true) && addRule(w, 17 * 60, 0x1f, false));
    CHECK(latest(w, 5 * DAY + 12 * 60, ago, on) && !on && ago == 19 * 60);          // Saturday noon: off since Friday 17:00
    CHECK(coming(w, 5 * DAY + 12 * 60, in, on) && on && in == 44 * 60);             // next: Monday 8:00
    CHECK(addRule(w, 8 * 60, 0x60, false));                                         // the same minute on other days is fine
  }
  CHECK(Switch::weekMinute(0) == 3 * DAY);                                          // 1 January 1970 was a Thursday
  CHECK(Switch::weekMinute(4 * DAY) == 0 && Switch::weekMinute(4 * DAY - 1) == WEEK - 1);
  CHECK(Switch::weekMinute(29966400) == 2 * DAY);                                   // 23 December 2026, a Wednesday, 20,810 days on

  // the switch: a press by hand stands until the next time in the list
  {
    Plan q;
    addRule(q, 18 * 60, EVERY_DAY, true); addRule(q, 23 * 60, EVERY_DAY, false);
    Switch s;
    const long monday = 4 * DAY + 2000 * WEEK;
    s.tick(q, -1);
    CHECK(!s.on && s.fired == -1);                              // no clock, nothing happens
    s.set(true);
    s.tick(q, -1);
    CHECK(s.on && s.byHand);                                    // by hand works with no clock
    s.tick(q, monday + 10 * 60);
    CHECK(!s.on && !s.byHand);                                  // the clock arrives: the list decides
    s.set(true);
    for (long m = monday + 10 * 60; m < monday + 18 * 60; m++) s.tick(q, m);
    CHECK(s.on && s.byHand);                                    // still on by hand, all afternoon
    s.tick(q, monday + 18 * 60);
    CHECK(s.on && !s.byHand);
    s.set(false);
    for (long m = monday + 18 * 60; m < monday + 23 * 60; m++) s.tick(q, m);
    CHECK(!s.on && s.byHand);
    s.tick(q, monday + 23 * 60 + 5);                            // it looks five minutes late: it still carries the time out
    CHECK(!s.on && !s.byHand);
    CHECK(s.onFor(monday + 23 * 60 + 10, 30) && s.on);
    s.tick(q, monday + 23 * 60 + 39);
    CHECK(s.on);
    s.tick(q, monday + 23 * 60 + 40);
    CHECK(!s.on && s.offAt == -1);
    CHECK(!s.onFor(-1, 30) && !s.onFor(monday, 0) && !s.onFor(monday, 721) && !s.on);
    CHECK(s.onFor(monday + DAY + 17 * 60 + 50, 120));           // "on for two hours" at 17:50
    s.tick(q, monday + DAY + 18 * 60);
    CHECK(s.on && s.offAt == -1 && !s.byHand);                  // the time in the list takes over, and it stays on till 23:00
    s.tick(q, monday + DAY + 19 * 60 + 50);
    CHECK(s.on);
    // after a power cut it starts off, and takes the state the list wants as soon as it knows the time
    Switch fresh;
    fresh.tick(q, monday + 2 * DAY + 20 * 60);
    CHECK(fresh.on);
    Switch fresh2;
    fresh2.tick(q, monday + 2 * DAY + 9 * 60);
    CHECK(!fresh2.on);
  }

  // many lists: a switch that is asked every minute, and one asked only now and then, agree with a plain walk through the week
  for (int round = 0; round < 300; round++) {
    Plan q;
    const int want = 1 + rnd() % MAX_RULES;
    for (int i = 0; i < want; i++) addRule(q, rnd() % DAY, 1 + rnd() % 127, rnd() % 2);
    bool truth = false, known = false;
    Switch every, lazy;
    const long start = 2900 * WEEK + rnd() % WEEK;
    bool ok = sound(q);
    for (long m = start - WEEK; m < start + 2 * WEEK && ok; m++) {
      const long wm = Switch::weekMinute(m);
      for (int i = 0; i < q.n; i++)
        if (q.r[i].minute == wm % DAY && (q.r[i].days >> (wm / DAY) & 1)) { truth = q.r[i].on; known = true; }
      if (m < start) continue;
      every.tick(q, m);
      if (rnd() % 37 == 0) lazy.tick(q, m);
      if (known && every.on != truth) ok = false;
      long a; bool o;
      if (latest(q, wm, a, o) != (q.n > 0) || (known && o != truth)) ok = false;
      long c; bool co;
      if (coming(q, wm, c, co)) {                               // the promised next time really is the next one
        const long at = Switch::weekMinute(m + c);
        bool there = false;
        for (int i = 0; i < q.n; i++) there |= q.r[i].minute == at % DAY && (q.r[i].days >> (at / DAY) & 1) && q.r[i].on == co;
        if (!there || c < 1 || c > WEEK) ok = false;
      }
    }
    lazy.tick(q, start + 2 * WEEK - 1);
    if (known && lazy.on != truth) ok = false;
    if (!ok) { CHECK(false); printf("round %d\n", round); break; }
  }
  checks++;

  if (failed) { printf("switch: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("switch: all %d checks passed\n", checks);
  return 0;
}
