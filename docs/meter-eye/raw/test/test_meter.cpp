// Checks the rules of Meter Eye on a computer.
//   g++ -std=c++17 test_meter.cpp -o test_meter && ./test_meter
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../firmware/meter_eye/meter_logic.h"

using namespace metereye;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// A pretend sensor on a pretend board. Time is kept in 64 bits here and handed on in 32, as the board has it.
struct Bench {
  Eye eye;
  uint64_t now = 4000000000ULL;          // close to where 32 bits run round, on purpose
  uint32_t seed = 12345;
  bool chatter = false;
  uint32_t loopUs = 2000;                // the main loop comes round this often
  explicit Bench(uint32_t imp = 1600) { eye.minGap = minGapUs(imp); eye.start(false, (uint32_t)now); }
  uint32_t rnd(uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; }
  // Lets time pass, with the main loop running.
  void wait(uint64_t us) {
    const uint64_t end = now + us;
    while (now + loopUs <= end) { now += loopUs; eye.idle((uint32_t)now); }
    now = end;
  }
  // Lets time pass while the main loop is busy with something else.
  void blocked(uint64_t us) { now += us; }
  void flip(bool light) {
    if (chatter) {                       // the comparator flips many times while the light rises or falls
      const int n = 4 + (int)rnd(20);
      for (int i = 0; i < n; i++) {
        eye.edge(light, (uint32_t)now); now += 20 + rnd(200);
        eye.edge(!light, (uint32_t)now); now += 20 + rnd(200);
      }
    }
    eye.edge(light, (uint32_t)now);
  }
  void blink(uint32_t widthUs) { flip(true); wait(widthUs); flip(false); }
  // Blinks as a meter does at `watts`, for `seconds`. Returns how many it made.
  uint32_t run(uint32_t imp, double watts, double seconds, uint32_t widthUs = 80000) {
    const double period = 3.6e12 / (imp * watts);
    const uint64_t end = now + (uint64_t)(seconds * 1e6);
    uint32_t made = 0;
    double next = (double)now;
    while ((uint64_t)next + widthUs < end) {
      if ((uint64_t)next > now) wait((uint64_t)next - now);
      blink(widthUs);
      made++;
      next += period;
    }
    if (end > now) wait(end - now);
    return made;
  }
};

static bool leap(uint32_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int main() {
  // the shortest time between two blinks
  CHECK(minGapUs(1600) == 90000);
  CHECK(minGapUs(3200) == 45000);
  CHECK(minGapUs(1000) == 144000);
  CHECK(minGapUs(6400) == 22500);
  CHECK(minGapUs(0) > 0);

  // clean blinks: 1000 W on a meter with 1600 blinks for a unit is one blink every 2.25 seconds
  {
    Bench b;
    const uint32_t made = b.run(1600, 1000, 600);
    CHECK(made == 267 || made == 266);
    CHECK(b.eye.blinks == made && b.eye.thrown == 0);
    CHECK(b.eye.gapUs >= 2249990 && b.eye.gapUs <= 2250010);
    const int32_t w = b.eye.watts(1600, b.eye.lastUs);
    CHECK(w >= 999 && w <= 1001);
    CHECK(!b.eye.stuck && !b.eye.quiet);
  }
  // the same with a comparator that flips many times on each edge
  {
    Bench b;
    b.chatter = true;
    const uint32_t made = b.run(1600, 1000, 600);
    CHECK(b.eye.blinks == made && b.eye.thrown == 0);
    const int32_t w = b.eye.watts(1600, b.eye.lastUs);
    CHECK(w >= 990 && w <= 1010);
  }
  // every load a home has, on four kinds of meter, with short and long blinks
  {
    const uint32_t imps[] = {1000, 1600, 3200, 6400};
    const double loads[] = {8, 60, 350, 1000, 2400, 5200, 9000, 13800};
    const uint32_t widths[] = {2000, 10000, 30000, 80000};
    int wrong = 0, runs = 0;
    for (uint32_t imp : imps)
      for (double load : loads)
        for (uint32_t width : widths) {
          const double period = 3.6e12 / (imp * load);
          if (period < width + 20000) continue;                // such a meter would have no dark between its blinks
          Bench b(imp);
          b.chatter = (runs & 1) != 0;
          const uint32_t made = b.run(imp, load, load < 100 ? 3600 : 120, width);
          b.wait(50000);                                       // the last blink is counted once it has been dark for 15 ms
          const int32_t w = b.eye.watts(imp, b.eye.lastUs);
          if (b.eye.blinks != made || b.eye.thrown != 0 || w < load * 0.98 - 1 || w > load * 1.02 + 1) {
            wrong++;
            printf("  wrong: %u blinks for a unit, %.0f W, blink of %u: made %u, counted %u, thrown %u, shows %d W\n", imp, load, width, made, b.eye.blinks, b.eye.thrown, w);
          }
          runs++;
        }
    CHECK(runs > 100);
    CHECK(wrong == 0);
    printf("  blinks: %d runs of loads from 8 W to 13,800 W, %d wrong\n", runs, wrong);
  }
  // how long a blink may be
  {
    const uint32_t widths[] = {500, 1400, 1600, 2000, 80000, 499000, 501000, 900000};
    const bool good[] = {false, false, true, true, true, true, false, false};
    for (int i = 0; i < 8; i++) {
      Bench b;
      b.wait(1000000);
      b.blink(widths[i]);
      b.wait(1000000);
      CHECK(b.eye.blinks == (good[i] ? 1u : 0u));
      CHECK(b.eye.thrown == (good[i] ? 0u : 1u));
      if (b.eye.blinks != (good[i] ? 1u : 0u)) printf("  a blink of %u: counted %u, thrown %u\n", widths[i], b.eye.blinks, b.eye.thrown);
    }
  }
  // a lamp that flickers on the mains: light and dark a hundred times a second
  {
    Bench b;
    b.run(1600, 1000, 30);
    const uint32_t before = b.eye.blinks;
    for (int i = 0; i < 1000; i++) { b.flip(true); b.wait(5000); b.flip(false); b.wait(5000); }
    CHECK(b.eye.blinks == before);                             // ten seconds of it, and nothing counted
    CHECK(b.eye.stuck);
    b.wait(1000000);
    CHECK(b.eye.blinks == before && b.eye.thrown == 1 && !b.eye.stuck);
    const uint32_t made = b.run(1600, 1000, 30);
    CHECK(b.eye.blinks == before + made);                      // and the meter is counted again afterwards
  }
  // 120 times a second, as in countries with 60 Hz
  {
    Bench b;
    for (int i = 0; i < 1200; i++) { b.flip(true); b.wait(4166); b.flip(false); b.wait(4167); }
    b.wait(1000000);
    CHECK(b.eye.blinks == 0 && b.eye.thrown == 1);
  }
  // light all the time: the sensor looks at a window
  {
    Bench b;
    b.flip(true);
    b.wait(1500000);
    CHECK(!b.eye.stuck);
    b.wait(1000000);
    CHECK(b.eye.stuck && b.eye.blinks == 0);
    b.wait(5000000000ULL);                                     // 83 minutes: the 32-bit time has run round
    CHECK(b.eye.stuck && b.eye.blinks == 0);
    b.flip(false);
    b.wait(1000000);
    CHECK(!b.eye.stuck && b.eye.blinks == 0 && b.eye.thrown == 1);
    b.blink(60000);
    b.wait(1000000);
    CHECK(b.eye.blinks == 1);
  }
  // faster than a home can draw: every second one is believed, on a meter with 1600
  {
    Bench b;
    for (int i = 0; i < 200; i++) { b.blink(20000); b.wait(30000); }
    b.wait(1000000);
    CHECK(b.eye.blinks == 100 && b.eye.thrown == 100);
    Bench c(3200);                                             // on a meter with 3200 the same blinks are possible
    for (int i = 0; i < 200; i++) { c.blink(20000); c.wait(30000); }
    c.wait(1000000);
    CHECK(c.eye.blinks == 200 && c.eye.thrown == 0);
  }
  // the main loop is busy for a while: nothing is lost, because the changes carry their own time
  {
    Bench b;
    b.wait(1000000);
    for (int i = 0; i < 50; i++) {
      b.flip(true); b.blocked(80000); b.flip(false);
      b.blocked(i % 3 == 0 ? 2170000 : 700000);
      b.wait(i % 3 == 0 ? 0 : 1470000);
    }
    b.wait(1000000);
    CHECK(b.eye.blinks == 50 && b.eye.thrown == 0);
    CHECK(b.eye.gapUs >= 2249000 && b.eye.gapUs <= 2251000);
  }
  // a change we did not see: told twice that it is dark
  {
    Bench b;
    b.wait(1000000);
    b.eye.edge(false, (uint32_t)b.now);
    b.eye.edge(false, (uint32_t)b.now + 50);
    b.blink(50000);
    b.wait(1000000);
    CHECK(b.eye.blinks == 1 && b.eye.thrown == 0);
  }
  // the board starts while the meter's light is on
  {
    Bench b;
    b.eye.start(true, (uint32_t)b.now);
    b.wait(30000);
    b.flip(false);
    b.wait(1000000);
    CHECK(b.eye.blinks == 1);
  }
  // the power falls while no blink comes, and is 0 after ten minutes
  {
    Bench b;
    b.run(1600, 1000, 60);
    const uint32_t last = b.eye.lastUs;
    CHECK(b.eye.watts(1600, last + 1000000) >= 999);           // one second later: still the last value
    const int32_t half = b.eye.watts(1600, last + 4500000);
    CHECK(half >= 499 && half <= 501);                         // twice the time: at most half the power
    const int32_t tenth = b.eye.watts(1600, last + 22500000);
    CHECK(tenth >= 99 && tenth <= 101);
    b.wait(601000000);
    CHECK(b.eye.quiet && b.eye.watts(1600, (uint32_t)b.now) == 0);
    CHECK(b.eye.ago((uint32_t)b.now) >= 600 && b.eye.ago((uint32_t)b.now) <= 604);
    b.wait(1300000000);                                        // more than half an hour: the old blink is forgotten
    CHECK(!b.eye.any && b.eye.ago((uint32_t)b.now) == -1);
    b.blink(80000);
    b.wait(100000);
    CHECK(b.eye.blinks > 0 && b.eye.any && !b.eye.quiet);
    CHECK(b.eye.watts(1600, (uint32_t)b.now) == -1);           // one blink does not say how much
    b.wait(2170000 - 100000);
    b.blink(80000);
    b.wait(100000);
    const int32_t again = b.eye.watts(1600, (uint32_t)b.now);
    CHECK(again >= 995 && again <= 1005);
  }
  // nothing at all since the start
  {
    Bench b;
    CHECK(b.eye.watts(1600, (uint32_t)b.now) == -1);
    b.wait(599000000);
    CHECK(b.eye.watts(1600, (uint32_t)b.now) == -1);
    b.wait(2000000);
    CHECK(b.eye.watts(1600, (uint32_t)b.now) == 0);
  }
  // three hours at a low load, across the place where the time runs round, twice
  {
    Bench b;
    const uint32_t made = b.run(1600, 200, 3 * 3600);
    CHECK(made == 960);
    CHECK(b.eye.blinks == made && b.eye.thrown == 0);
  }
  // a pause of 75 minutes, longer than the 32-bit time, and then on
  {
    Bench b;
    const uint32_t one = b.run(1600, 500, 120);
    b.wait(4500000000ULL);
    const uint32_t two = b.run(1600, 500, 120);
    CHECK(b.eye.blinks == one + two && b.eye.thrown == 0);
    const int32_t w = b.eye.watts(1600, b.eye.lastUs);
    CHECK(w >= 499 && w <= 501);
  }

  // amounts of money
  CHECK(toHundredths("125") == 12500);
  CHECK(toHundredths("125.5") == 12550);
  CHECK(toHundredths("125.50") == 12550);
  CHECK(toHundredths("125,5") == 12550);
  CHECK(toHundredths("0.05") == 5);
  CHECK(toHundredths(".5") == 50);
  CHECK(toHundredths("5.") == 500);
  CHECK(toHundredths(" 12 ") == 1200);
  CHECK(toHundredths("0") == 0);
  CHECK(toHundredths("9999999.99") == 999999999);
  CHECK(toHundredths("10000000") == -1);
  CHECK(toHundredths("") == -1);
  CHECK(toHundredths(" ") == -1);
  CHECK(toHundredths(".") == -1);
  CHECK(toHundredths("abc") == -1);
  CHECK(toHundredths("12.345") == -1);
  CHECK(toHundredths("-5") == -1);
  CHECK(toHundredths("1e3") == -1);
  CHECK(toHundredths("12 5") == -1);
  CHECK(toHundredths("12.5.1") == -1);

  // the month of every day from 1970 to 2100, against a slow way of counting
  {
    static const int LEN[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    uint32_t day = 0;
    int wrong = 0;
    for (uint32_t y = 1970; y <= 2100; y++)
      for (uint32_t m = 0; m < 12; m++) {
        const int len = LEN[m] + (m == 1 && leap(y) ? 1 : 0);
        for (int d = 0; d < len; d++, day++)
          if (monthOf(day) != y * 12 + m) wrong++;
      }
    CHECK(day == 47847);
    CHECK(wrong == 0);
    CHECK(monthOf(0) == 1970 * 12);
    CHECK(monthOf(20810) == 2026 * 12 + 11);                   // 23 December 2026
  }

  // the book is saved as it is: its size must not change by accident
  CHECK(sizeof(Book) == 4 * (9 + HOURS + DAYS + MONTHS + 6));
  CHECK(sizeof(Book) == 348);

  const uint32_t T0 = 20810u * 86400u + 6 * 3600;              // 23 December 2026, 06:00 local time

  // before the clock is known
  {
    Book k;
    CHECK(k.sound());
    k.add(10);
    CHECK(k.total == 10 && k.loose == 10 && k.today() == 10);
    CHECK(k.hourBack(0) == 0 && k.perDay() == 0);
    k.roll(T0);
    CHECK(k.loose == 0 && k.hourBack(0) == 10 && k.dayBack(0) == 10 && k.monthBack(0) == 10 && k.today() == 10);
    CHECK(k.firstDay == 20810 && k.monthAt == 2026 * 12 + 11);
    k.add(5);
    CHECK(k.total == 15 && k.hourBack(0) == 15);
    k.roll(T0 + 3600);
    CHECK(k.hourBack(0) == 0 && k.hourBack(1) == 15 && k.dayBack(0) == 15);
    k.add(7);
    k.roll(T0 + 18 * 3600);                                    // midnight
    CHECK(k.dayBack(0) == 0 && k.dayBack(1) == 22 && k.hourBack(17) == 7 && k.hourBack(18) == 15);
    CHECK(k.monthBack(0) == 22);
    k.roll(T0 + 24 * 3600);
    CHECK(k.hourBack(23) == 7);                                // the oldest hour still shown
    k.roll(T0 + 25 * 3600);
    CHECK(k.hourBack(23) == 0 && k.dayBack(1) == 22 && k.total == 22);
  }
  // 400 days, minute by minute, against sums kept in a second way
  {
    Book k;
    static uint32_t perDay[400], perMonth[30000];
    uint32_t seed = 99, total = 0;
    memset(perDay, 0, sizeof perDay);
    memset(perMonth, 0, sizeof perMonth);
    int wrongHours = 0;
    uint32_t lastHour[24] = {0};
    for (uint32_t minute = 0; minute < 400u * 1440u; minute++) {
      const uint32_t local = T0 + minute * 60;
      k.roll(local);
      seed = seed * 1664525u + 1013904223u;
      const uint32_t n = (seed >> 16) % 40;                    // up to 1.5 kW
      k.add(n);
      total += n;
      const uint32_t day = local / 86400 - 20810;
      perDay[day] += n;
      perMonth[monthOf(local / 86400)] += n;
      const uint32_t hour = (local / 3600) % 24;
      if (local % 3600 == 0) lastHour[hour] = 0;
      lastHour[hour] += n;
      if (minute > 1440 && minute % 1440 == 777)
        for (int back = 0; back < 24; back++)
          if (k.hourBack(back) != lastHour[((local / 3600) - back) % 24]) wrongHours++;
    }
    const uint32_t end = T0 + (400u * 1440u - 1) * 60, lastDay = end / 86400 - 20810;
    CHECK(k.total == total);
    CHECK(wrongHours == 0);
    int wrongDays = 0, wrongMonths = 0;
    for (int back = 0; back < DAYS; back++)
      if (k.dayBack(back) != perDay[lastDay - back]) wrongDays++;
    for (int back = 0; back < MONTHS; back++)
      if (k.monthBack(back) != perMonth[monthOf(end / 86400) - back]) wrongMonths++;
    CHECK(wrongDays == 0);
    CHECK(wrongMonths == 0);
    CHECK(k.dayBack(DAYS) == 0 && k.monthBack(MONTHS) == 0 && k.hourBack(HOURS) == 0);
    uint64_t week = 0;
    for (int back = 1; back <= 7; back++) week += perDay[lastDay - back];
    CHECK(k.perDay() == (uint32_t)(week / 7));

    // saved and read back, as the board does it
    uint8_t flash[sizeof(Book)];
    memcpy(flash, &k, sizeof k);
    Book r;
    memcpy(&r, flash, sizeof r);
    CHECK(r.sound() && r.total == total && r.dayBack(3) == perDay[lastDay - 3] && r.monthAt == k.monthAt);

    // the board was off for three days
    Book off = k;
    off.roll(end + 3 * 86400);
    CHECK(off.dayBack(0) == 0 && off.dayBack(1) == 0 && off.dayBack(2) == 0 && off.dayBack(3) == perDay[lastDay]);
    CHECK(off.dayBack(10) == perDay[lastDay - 7] && off.hourBack(0) == 0 && off.hourBack(23) == 0);
    CHECK(off.total == total);
    // and for two months
    Book away = k;
    away.roll(end + 62 * 86400);
    away.add(4);
    int left = 0;
    for (int back = 1; back < DAYS; back++) left += away.dayBack(back) ? 1 : 0;
    CHECK(left == 0 && away.dayBack(0) == 4 && away.monthBack(0) == 4 && away.monthBack(1) == 0);
    CHECK(away.monthBack(3) == perMonth[monthOf(end / 86400) - 1]);
    CHECK(away.total == total + 4);

    // the clock jumps back two hours: nothing is lost, and nothing moves until the time has caught up
    Book back = k;
    const uint32_t hourNow = back.hourBack(0), dayNow = back.dayBack(0);
    back.roll(end - 7200);
    back.add(9);
    CHECK(back.hourBack(0) == hourNow + 9 && back.dayBack(0) == dayNow + 9 && back.hourAt == k.hourAt);
    back.roll(end + 60);
    CHECK(back.hourAt == (end + 60) / 3600);
  }
  // how much a day, from whole days only
  {
    Book k;
    k.roll(T0);
    k.add(5000);                                               // the first day is not a whole one
    CHECK(k.perDay() == 0);
    k.roll(T0 + 86400);
    k.add(16000);
    CHECK(k.perDay() == 0);                                    // yesterday was the first day
    k.roll(T0 + 2 * 86400);
    CHECK(k.perDay() == 16000);
    k.add(8000);
    k.roll(T0 + 3 * 86400);
    CHECK(k.perDay() == 12000);
    for (int d = 4; d <= 12; d++) { k.add(1600); k.roll(T0 + d * 86400); }
    CHECK(k.perDay() == 1600);                                 // the last seven whole days
  }
  // the money on a prepaid meter
  {
    Book k;
    k.price = 800;                                             // Tk 8.00 for a unit
    k.warn = 10000;                                            // warn below Tk 100
    CHECK(!k.low() && k.left() == 0 && k.daysLeft10() == -1);
    k.roll(T0);
    k.add(3000);
    k.setBalance(50000, 1798000000);                           // Tk 500 on the meter now
    CHECK(k.left() == 50000 && !k.low());
    k.add(1600);                                               // one unit
    CHECK(k.left() == 49200);
    k.add(800);
    CHECK(k.left() == 48800);
    CHECK(k.daysLeft10() == -1);                               // no whole day yet
    k.roll(T0 + 86400);
    k.add(16000);                                              // ten units in a day
    k.roll(T0 + 2 * 86400);
    CHECK(k.perDay() == 16000);
    CHECK(k.left() == 40800);
    CHECK(k.daysLeft10() == 51);                               // Tk 408 at Tk 80 a day: 5.1 days
    k.add(16000 * 4);
    CHECK(k.left() == 8800 && k.low());
    CHECK(k.daysLeft10() == 11);
    k.add(16000 * 2);
    CHECK(k.left() == -7200 && k.low() && k.daysLeft10() == 0);
    k.setBalance(100000, 1798600000);                          // topped up
    CHECK(k.left() == 100000 && !k.low());
    k.imp = 3200;                                              // the same blinks are half the units
    k.add(3200);
    CHECK(k.left() == 99200);
    k.price = 0;
    CHECK(!k.low() && k.daysLeft10() == -1);
    // starting again keeps the settings
    k.price = 950;
    k.clear();
    CHECK(k.total == 0 && k.hourAt == 0 && !k.hasBalance && k.imp == 3200 && k.price == 950 && k.warn == 10000 && k.sound());
    // a very large count does not run over
    k.imp = 1600; k.price = 2000;
    k.setBalance(999999999, 1);
    k.add(4000000000u);
    CHECK(k.left() == -99999999);
  }
  // what counts as a sound book
  {
    Book k;
    k.imp = 50; CHECK(!k.sound());
    k.imp = 100; CHECK(k.sound());
    k.imp = 20000; CHECK(k.sound());
    k.imp = 20001; CHECK(!k.sound());
    k.imp = 1600; k.version = 7; CHECK(!k.sound());
  }
  // a whole day on the pretend sensor: a fridge at night, cooking in the evening
  {
    Bench b;
    b.chatter = true;
    Book k;
    k.roll(T0);
    const double load[] = {150, 150, 300, 1200, 400, 250, 250, 900, 2200, 3100, 600, 200};   // two hours each
    double units = 0;
    uint32_t seen = 0, local = T0;
    for (double w : load) {
      for (int quarter = 0; quarter < 8; quarter++) {
        b.run(1600, w, 900);
        local += 900;
        k.roll(local);
        k.add(b.eye.blinks - seen);
        seen = b.eye.blinks;
      }
      units += w * 2 / 1000;
    }
    const double counted = (double)k.total / 1600;
    CHECK(b.eye.thrown == 0);
    CHECK(counted > units - 0.07 && counted <= units + 0.001);  // at most one blink short in each quarter of an hour
    CHECK(k.dayBack(0) + k.dayBack(1) == k.total);
    printf("  a day: %.2f units used, %.2f counted\n", units, counted);
  }

  if (failed) { printf("meter: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("meter: all %d checks passed\n", checks);
  return 0;
}
