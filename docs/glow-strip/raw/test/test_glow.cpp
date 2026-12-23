// Checks of the rules of Glow Strip on a computer:  g++ -std=c++17 test_glow.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/glow_strip/glow_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 5;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace glow;

static uint8_t px[LEDS_MOST * 3];
static Pulse wire[LEDS_MOST * 24];
static uint32_t total(int count) { uint32_t s = 0; for (int i = 0; i < count * 3; i++) s += px[i]; return s; }
// Monday 00:00 is 0. Day 0 is Monday.
static uint32_t at(int day, int hour, int minute, int second = 0) { return (uint32_t)(day * 86400 + hour * 3600 + minute * 60 + second); }

int main() {
  // ---- steady light
  Look look;
  render(look, 0, 30, px);
  CHECK(total(30) == 0);                                                              // off is dark
  look.on = 1; look.bright = 100; look.r = 255; look.g = 128; look.b = 0;
  render(look, 0, 30, px);
  CHECK(px[0] == 255 && px[1] == 128 && px[2] == 0 && px[87] == 255 && px[88] == 128 && px[89] == 0);
  look.bright = 50;
  render(look, 12345, 30, px);
  CHECK(px[0] == 63 && px[1] == 32 && px[2] == 0);                                    // half on the slider is a quarter of the power
  { uint32_t last = 0; bool rising = true, lit = true;                                 // more on the slider is never less light, and 1 is still light
    for (int b = 1; b <= 100; b++) { look.bright = (uint8_t)b; render(look, 0, 10, px); rising &= total(10) >= last; lit &= total(10) > 0; last = total(10); }
    CHECK(rising && lit); }
  look.bright = 1; look.r = 0; look.g = 0; look.b = 0;
  render(look, 0, 10, px);
  CHECK(total(10) == 0);                                                              // black stays black
  look.r = 10; look.g = 200; look.b = 30;
  render(look, 0, 4, px);
  CHECK(px[0] == 0 && px[1] == 1 && px[2] == 0);                                      // the faintest step keeps the strongest colour
  look.bright = 100;
  render(look, 0, 10, px, 0);
  CHECK(total(10) == 0);
  render(look, 0, 10, px, 50);
  CHECK(px[1] == 100);

  // ---- the moving looks
  look = Look(); look.on = 1; look.bright = 100; look.mode = COLOURS;
  { bool full = true, moved = false; uint8_t first[3];
    for (uint64_t ms = 0; ms < 61200; ms += 300) {
      render(look, ms, 60, px);
      if (!ms) memcpy(first, px, 3);
      moved |= memcmp(first, px, 3) != 0;
      for (int i = 0; i < 60; i++) { const uint8_t *p = px + i * 3; const int hi = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]); full &= hi == 255 && (p[0] == 0 || p[1] == 0 || p[2] == 0); }
    }
    CHECK(full && moved);                                                             // always a pure colour of the ring, and it moves
    render(look, 0, 3, px); uint8_t again[9]; memcpy(again, px, 9);
    render(look, 61200, 3, px);
    CHECK(!memcmp(again, px, 9)); }                                                   // once round in 61.2 seconds
  for (uint32_t h = 0; h < 1530; h++) { uint8_t r, g, b; wheel(h, r, g, b); if ((r != 255 && g != 255 && b != 255) || (r && g && b)) { CHECK(false); break; } }
  checks++;
  look.mode = BREATHE; look.r = 255; look.g = 255; look.b = 255;
  render(look, 0, 5, px); const int low = px[0];
  render(look, 3000, 5, px); const int high = px[0];
  render(look, 6000, 5, px);
  CHECK(low == 38 && high == 255 && px[0] == low);                                    // from 15 percent up to full and back in six seconds
  look.mode = CANDLE; look.r = 255; look.g = 120; look.b = 20;
  { int lowest = 255, highest = 0; bool groups = true, differ = false;
    for (uint64_t ms = 0; ms < 20000; ms += 37) {
      render(look, ms, 12, px);
      for (int i = 0; i < 12; i++) { lowest = px[i * 3] < lowest ? px[i * 3] : lowest; highest = px[i * 3] > highest ? px[i * 3] : highest; }
      groups &= px[0] == px[3] && px[3] == px[6];
      differ |= px[0] != px[9];
    }
    CHECK(lowest >= 255 * 55 / 100 - 1 && highest <= 255 && highest - lowest > 60 && groups && differ); }

  // ---- power
  memset(px, 255, 30 * 3);
  CHECK(milliamps(px, 30) == 30 + 30 * 60);                                           // thirty lights, full white: 1.83 amperes
  memset(px, 0, sizeof px);
  CHECK(milliamps(px, 150) == 150 && limit(px, 150, 100) == 100);                     // dark lights cannot be dimmed further
  for (int round = 0; round < 3000; round++) {
    const int count = 1 + (int)(rnd() % LEDS_MOST);
    const uint32_t most = 50 + rnd() % 4000;
    for (int i = 0; i < count * 3; i++) px[i] = (uint8_t)(rnd() % (round % 3 ? 256 : 40));
    uint8_t before[3]; memcpy(before, px, 3);
    const uint32_t was = milliamps(px, count);
    const int kept = limit(px, count, most);
    const uint32_t now = milliamps(px, count);
    const bool ok = was <= most ? (kept == 100 && now == was) : (kept < 100 && (now <= most || now == (uint32_t)count) && px[0] <= before[0]);
    if (!ok) { printf("  %d lights, most %u mA: was %u, now %u, kept %d\n", count, most, was, now, kept); CHECK(false); break; }
    if (was > most && most > (uint32_t)count + 60 && now + now / 10 + 25 < most) { printf("  dimmed too far: %d lights, most %u, now %u\n", count, most, now); CHECK(false); break; }
  }
  checks++;
  memset(px, 255, 150 * 3);
  CHECK(limit(px, 150, 400) == 2 && milliamps(px, 150) <= 400 && px[0] == px[1] && px[0] > 0);   // a whole 5 metre strip on a phone charger: very dim, all the same

  // ---- the wire
  for (int round = 0; round < 200; round++) {
    const int count = 1 + (int)(rnd() % 40);
    for (int i = 0; i < count * 3; i++) px[i] = (uint8_t)rnd();
    const size_t n = pulses(px, count, wire);
    bool ok = n == (size_t)count * 24;
    for (int i = 0; i < count && ok; i++) {
      uint32_t word = 0;
      for (int b = 0; b < 24; b++) word = word << 1 | (wire[i * 24 + b].high > wire[i * 24 + b].low ? 1u : 0u);
      ok = word == ((uint32_t)px[i * 3 + 1] << 16 | (uint32_t)px[i * 3] << 8 | px[i * 3 + 2]);       // green, red, blue
    }
    CHECK(ok);
  }
  { const double tick = 0.025;                                                         // millionths of a second. The data sheet allows 0.15 either way
    auto near = [](double got, double want) { return got > want - 0.15 && got < want + 0.15; };
    CHECK(near(ZERO_HIGH * tick, 0.40) && near(ZERO_LOW * tick, 0.85) && near(ONE_HIGH * tick, 0.80) && near(ONE_LOW * tick, 0.45));
    CHECK((ZERO_HIGH + ZERO_LOW) * tick == 1.25 && (ONE_HIGH + ONE_LOW) * tick == 1.25); }

  // ---- the days of the week from the clock
  CHECK(weekSecond(0, 0) == at(3, 0, 0));                                             // 1 January 1970 was a Thursday
  CHECK(weekSecond(1798000000, 0) == at(2, 4, 26, 40));                               // 23 December 2026, a Wednesday, 04:26:40 in Greenwich
  CHECK(weekSecond(1798000000, 360) == at(2, 10, 26, 40));                            // the same moment in Dhaka
  CHECK(weekSecond(1798000000, -600) == at(1, 18, 26, 40));                           // and in Hawaii it is still Tuesday
  CHECK(weekSecond(4 * 86400 - 1, 0) == at(6, 23, 59, 59) && weekSecond(4 * 86400, 0) == 0);

  // ---- the wake-up light
  Wake w;
  CHECK(wakeLevel(w, at(0, 6, 30)) == -1);                                            // not switched on
  w.enabled = 1; w.minute = 390; w.lead = 20; w.days = 0x1F;                          // 06:30, Monday to Friday
  CHECK(wakeLevel(w, at(0, 6, 9, 59)) == -1 && wakeLevel(w, at(0, 6, 10)) == 0 && wakeLevel(w, at(0, 6, 20)) == 500 && wakeLevel(w, at(0, 6, 29, 59)) == 999);
  CHECK(wakeLevel(w, at(0, 6, 30)) == 1000 && wakeLevel(w, at(0, 6, 59, 59)) == 1000 && wakeLevel(w, at(0, 7, 0)) == -1);
  CHECK(wakeLevel(w, at(4, 6, 25)) == 750 && wakeLevel(w, at(5, 6, 25)) == -1 && wakeLevel(w, at(6, 6, 30)) == -1);    // not on Saturday and Sunday
  { int last = -1; bool rising = true; for (uint32_t s = at(1, 6, 10); s < at(1, 6, 30); s++) { const int l = wakeLevel(w, s); rising &= l >= last; last = l; } CHECK(rising && last == 999); }
  w.minute = 5; w.lead = 20; w.days = 0x01;                                           // Monday 00:05: it begins on Sunday night
  CHECK(wakeLevel(w, at(6, 23, 44, 59)) == -1 && wakeLevel(w, at(6, 23, 45)) == 0 && wakeLevel(w, at(6, 23, 55)) == 500 && wakeLevel(w, at(0, 0, 4)) == 950 && wakeLevel(w, at(0, 0, 34, 59)) == 1000 && wakeLevel(w, at(0, 0, 35)) == -1);
  w.days = 0; CHECK(wakeLevel(w, at(0, 0, 5)) == -1);
  w.days = 0x7F; w.minute = 1440; CHECK(wakeLevel(w, at(0, 0, 0)) == -1);
  w.minute = 390; w.lead = 0; CHECK(wakeLevel(w, at(2, 6, 29)) == 0 && wakeLevel(w, at(2, 6, 28, 59)) == -1);     // a lead of nothing counts as one minute
  renderWake(0, 5, px);
  CHECK(px[0] == 2 && px[1] == 0 && px[2] == 0);                                      // the morning begins as a faint red
  renderWake(1000, 5, px);
  CHECK(px[0] == 255 && px[1] == 160 && px[2] == 70 && px[12] == 255);                // and ends as a full warm white
  { uint32_t last = 0; bool rising = true; for (int l = 0; l <= 1000; l++) { renderWake(l, 8, px); rising &= total(8) >= last; last = total(8); } CHECK(rising); }

  // ---- the sleep timer
  CHECK(sleepFactor(5000, 0) == 100 && sleepFactor(0, 1800000) == 100 && sleepFactor(1740000, 1800000) == 100 && sleepFactor(1770000, 1800000) == 51);
  CHECK(sleepFactor(1799999, 1800000) == 1 && sleepFactor(1800000, 1800000) == 0 && sleepFactor(9000000, 1800000) == 0);
  { uint32_t last = 100; bool falling = true; for (uint64_t t = 1700000; t <= 1800000; t += 100) { const uint32_t f = sleepFactor(t, 1800000); falling &= f <= last; last = f; } CHECK(falling); }

  // ---- what people type
  uint8_t r, g, b;
  CHECK(readColour("ff8800", r, g, b) && r == 255 && g == 136 && b == 0 && readColour("#0A0b0C", r, g, b) && r == 10 && g == 11 && b == 12);
  for (const char *bad : {"", "#", "ff880", "ff88000", "gg8800", "ff 800", "#ff880"}) CHECK(!readColour(bad, r, g, b));
  CHECK(readTime("6:30") == 390 && readTime("06:30") == 390 && readTime("0:00") == 0 && readTime("23:59") == 1439);
  for (const char *bad : {"", "24:00", "6:60", "6.30", "630", "6:3", "6:300", "-1:00", "006:30"}) CHECK(readTime(bad) == -1);
  CHECK(readNumber("30", 1, 300) == 30 && readNumber("300", 1, 300) == 300 && readNumber("301", 1, 300) == -1 && readNumber("0", 1, 300) == -1 && readNumber("", 1, 300) == -1 && readNumber("3x", 1, 300) == -1 && readNumber("99999999", 1, 300) == -1);
  long z = 0;
  CHECK(readZone("6", z) && z == 360 && readZone("5.5", z) && z == 330 && readZone("-3", z) && z == -180 && readZone("5.75", z) && z == 345 && readZone("+14", z) && z == 840);
  for (const char *bad : {"", "x", "15", "-13", "5.3", "6 ", "6.5.5"}) CHECK(!readZone(bad, z));

  if (failed) { printf("glow: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("glow: all %d checks passed\n", checks);
  return 0;
}
