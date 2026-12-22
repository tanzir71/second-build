// Checks of the rules of Plant Water on a computer:  g++ -std=c++17 test_water.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include "../firmware/plant_water/water_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 99;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace water;

// A pot: the soil dries a little every hour, and gains when water arrives.
struct Pot {
  double moisture = 60;
  bool tankEmpty = false;
  double gainPerSecond = 3, lossPerHour = 1.5;
  double pumpSeconds = 0;
  void second(bool pumpOn) {
    moisture -= lossPerHour / 3600;
    if (pumpOn) { pumpSeconds++; if (!tankEmpty) moisture += gainPerSecond; }
    if (moisture < 0) moisture = 0;
    if (moisture > 100) moisture = 100;
  }
};

int main() {
  Settings s;
  // the percentage
  CHECK(percent(s, 2900) == 0 && percent(s, 1300) == 100 && percent(s, 2100) == 50);
  CHECK(percent(s, 3200) == 0 && percent(s, 1000) == 100);          // beyond the two marks it stays at the end
  CHECK(percent(s, 199) == -1 && percent(s, 3951) == -1 && percent(s, 0) == -1 && percent(s, 4095) == -1);
  { Settings b = s; b.wetRaw = 2700; CHECK(!calibrated(b) && percent(b, 2800) == -1); }   // dry and wet too close
  { Settings b = s; b.dryRaw = 1300; b.wetRaw = 2900; CHECK(percent(b, 2000) == -1); }    // the wrong way round
  { Settings b = s; b.wetRaw = 100; CHECK(percent(b, 2000) == -1); }
  for (int raw = 1300; raw < 2900; raw++) CHECK(percent(s, raw) >= percent(s, raw + 1));  // wetter soil never reads drier

  // the middle of nine
  { Median m; CHECK(m.value() == -1); for (int v : {2000, 2010, 4000, 1990, 2005}) m.add(v); CHECK(m.value() == 2005 && !m.full());
    for (int i = 0; i < 9; i++) m.add(1500 + i); CHECK(m.full() && m.value() == 1504);
    m.add(0); m.add(4095); CHECK(m.value() >= 1502 && m.value() <= 1508); }

  // what may be set
  CHECK(setBelow(s, 40) && s.below == 40 && !setBelow(s, 4) && !setBelow(s, 91) && s.below == 40 && setBelow(s, 35));
  CHECK(setSeconds(s, 8) && !setSeconds(s, 0) && !setSeconds(s, 31) && s.seconds == 8 && setSeconds(s, 5));
  CHECK(setGap(s, 90) && !setGap(s, 9) && !setGap(s, 1441) && s.gapMinutes == 90 && setGap(s, 60));
  CHECK(setMaxPerDay(s, 3) && !setMaxPerDay(s, 0) && !setMaxPerDay(s, 13) && s.maxPerDay == 3 && setMaxPerDay(s, 6));

  // one dry spell: the pump runs for exactly the set seconds, then waits
  {
    Brain b;
    uint32_t t = 1000;
    b.tick(s, t, 50);
    CHECK(!b.pumpOn() && b.total == 0);
    b.tick(s, ++t, 34);
    CHECK(b.pumpOn() && b.total == 1 && b.log[0].before == 34 && !b.log[0].byHand);
    int on = 1;
    for (int i = 0; i < 20; i++) { b.tick(s, ++t, 34); on += b.pumpOn(); }
    CHECK(on == 5 && b.state == SOAKING);
    for (int i = 0; i < 19 * 60; i++) b.tick(s, ++t, 30);            // still dry while it soaks: no second run
    CHECK(b.total == 1 && b.state == SOAKING);
    for (int i = 0; i < 2 * 60; i++) b.tick(s, ++t, 45);             // the water arrived
    CHECK(b.state == IDLE && b.misses == 0 && b.fault == FINE && b.total == 1);
    for (int i = 0; i < 30 * 60; i++) b.tick(s, ++t, 20);            // dry again, but the hour is not over
    CHECK(b.total == 1);
    for (int i = 0; i < 12 * 60; i++) b.tick(s, ++t, 20);
    CHECK(b.total == 2);
  }

  // an empty tank: three runs with no gain, then it stops and waits for a person
  {
    Brain b;
    uint32_t t = 0;
    for (int i = 0; i < 6 * 3600; i++) b.tick(s, ++t, 20);
    CHECK(b.total == 3 && b.fault == NO_EFFECT && !b.pumpOn());
    for (int i = 0; i < 48 * 3600; i++) b.tick(s, ++t, 20);
    CHECK(b.total == 3);
    CHECK(b.byHand(s, t, 20) == STARTED && b.total == 4);            // trying the pump by hand is allowed
    for (int i = 0; i < 3600; i++) b.tick(s, ++t, 20);
    CHECK(b.total == 4 && b.fault == NO_EFFECT);
    b.goOn();
    CHECK(b.fault == FINE && b.misses == 0);
    for (int i = 0; i < 3600; i++) b.tick(s, ++t, 20);
    CHECK(b.total == 5);
  }

  // a sensor that is unplugged: no watering, and it comes back by itself
  {
    Brain b;
    uint32_t t = 0;
    for (int i = 0; i < 3600; i++) b.tick(s, ++t, -1);
    CHECK(b.total == 0 && b.fault == SENSOR);
    b.tick(s, ++t, 60);
    CHECK(b.fault == FINE);
    b.tick(s, ++t, 10);
    CHECK(b.total == 1);
  }

  // never more than the daily limit, by itself or by hand
  {
    Brain b;
    Settings q = s;
    q.gapMinutes = 10; q.soakMinutes = 1; q.maxPerDay = 4;
    uint32_t t = 0;
    int moisture = 20;
    for (int i = 0; i < 20 * 3600; i++) { b.tick(q, ++t, moisture); if (b.pumpOn()) moisture = 20 + (int)(b.total % 2) * 5; }   // it always "works" a little
    CHECK(b.total == 4);
    CHECK(b.byHand(q, t, 20) == ENOUGH_TODAY && b.total == 4);
    for (int i = 0; i < 5 * 3600; i++) b.tick(q, ++t, 20);            // 25 hours after the first one
    CHECK(b.total >= 5 && b.total <= 8);
    Brain c;
    CHECK(c.byHand(q, 50, 60) == STARTED && c.byHand(q, 51, 60) == PUMP_IS_ON && c.log[0].byHand);
  }

  // many pots and many settings, a week each: the pump never breaks its own rules
  for (int round = 0; round < 400; round++) {
    Settings q;
    setBelow(q, 10 + rnd() % 70); setSeconds(q, 1 + rnd() % 30); setGap(q, 10 + rnd() % 300); setMaxPerDay(q, 1 + rnd() % 12);
    q.soakMinutes = (uint16_t)(1 + rnd() % 40);
    Pot pot;
    pot.moisture = rnd() % 100; pot.gainPerSecond = (rnd() % 50) / 10.0; pot.lossPerHour = 0.2 + (rnd() % 60) / 10.0;
    Brain b;
    uint32_t t = rnd() % 2 ? 0 : 0xFFFFFFFFu - 200000;                // also across the point where the counter runs over
    uint32_t lastStart = 0, run = 0, longest = 0;
    uint32_t starts[4096];
    int n = 0;
    bool was = false, ok = true;
    for (int i = 0; i < 7 * 86400 && ok; i++) {
      t++;
      if (i == 3 * 86400) pot.tankEmpty = round % 3 == 0;
      const bool sensorOff = round % 5 == 0 && i % 50000 > 49000;
      if (rnd() % 40000 == 0) b.byHand(q, t, (int)pot.moisture);
      if (rnd() % 200000 == 0) b.goOn();
      b.tick(q, t, sensorOff ? -1 : (int)pot.moisture);
      const bool on = b.pumpOn();
      if (on && !was) {
        if (n && !b.log[0].byHand && t - lastStart < (uint32_t)q.gapMinutes * 60) ok = false;      // too soon after the last one
        int day = 1;
        for (int k = n - 1; k >= 0 && t - starts[k] < 86400; k--) day++;
        if (day > q.maxPerDay) ok = false;                                                        // too many in 24 hours
        if (!b.log[0].byHand && (sensorOff || (int)pot.moisture >= q.below)) ok = false;             // it was not dry, or it could not know
        lastStart = t; if (n < 4096) starts[n++] = t;
        run = 0;
      }
      if (on) { run++; if (run > longest) longest = run; if (run > q.seconds) ok = false; }         // never longer than set
      was = on;
      pot.second(on);
    }
    if (!ok) { CHECK(false); printf("round %d broke a rule\n", round); break; }
  }
  checks++;

  // after a start it waits one full gap before it waters on its own, and a press by hand still works
  {
    Settings q;
    Brain b;
    b.justStarted(q, 0);
    CHECK(b.waitLeft(q, 0) == 3600 && b.waitLeft(q, 3000) == 600);
    for (uint32_t t = 0; t < 3600; t++) b.tick(q, t, 10);
    CHECK(b.total == 0 && b.state == IDLE);
    b.tick(q, 3600, 10);
    CHECK(b.total == 1 && b.pumpOn() && !b.waiting);
    CHECK(b.waitLeft(q, 3700) == 3500);
    Brain h;
    h.justStarted(q, 0);
    CHECK(h.byHand(q, 30, 10) == STARTED && h.pumpOn());
    for (uint32_t t = 30; t < 3630; t++) h.tick(q, t, 10);
    CHECK(h.total == 1);                                       // the gap after the press by hand holds too
    h.tick(q, 3630, 10);
    CHECK(h.total == 2);
    Brain late;                                                // a start close to where the counter of seconds turns over
    late.justStarted(q, 0xfffff000u);
    late.tick(q, 0xfffff000u + 3599, 10);
    CHECK(late.total == 0 && late.waitLeft(q, 0xfffff000u + 3599) == 1);
    late.tick(q, 0xfffff000u + 3600, 10);
    CHECK(late.total == 1);
  }

  // the power dipped while the pump ran, twice: it waits for a person
  {
    Settings q;
    Brain b;
    b.powerFault();
    for (uint32_t t = 0; t < 200000; t += 7) b.tick(q, t, 5);
    CHECK(b.total == 0 && b.fault == POWER);
    b.tick(q, 200001, -1);
    CHECK(b.fault == POWER);                                   // a lost sensor does not hide it
    CHECK(b.byHand(q, 200010, 5) == STARTED);                  // the pump can be tried by hand
    for (uint32_t t = 200010; t < 200020; t++) b.tick(q, t, 5);
    CHECK(!b.pumpOn() && b.fault == POWER);
    b.goOn();
    CHECK(b.fault == FINE);
  }

  if (failed) { printf("water: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("water: all %d checks passed\n", checks);
  return 0;
}
