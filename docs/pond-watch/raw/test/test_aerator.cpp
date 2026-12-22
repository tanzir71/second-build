// g++ -std=c++17 test_aerator.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include "../firmware/pond_watch/aerator_logic.h"
static int fails = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static PondInput at(int h, int m = 0) { PondInput i; i.clockOk = true; i.minute = h * 60 + m; return i; }

int main() {
  PondRules r;
  { Aerator a; CHECK(a.on); PondInput i; a.update(10, i, r); CHECK(a.on && a.why == Why::ClockUnknown); }        // no clock: stay on
  { Aerator a; a.update(4000, at(12), r); CHECK(!a.on); a.update(5000, at(21, 59), r); CHECK(!a.on);
    a.update(5060, at(22), r); CHECK(a.on && a.why == Why::Night); a.update(6000, at(4), r); CHECK(a.on && a.why == Why::BeforeDawn);
    a.update(50000, at(7, 59), r); CHECK(a.on); a.update(50060, at(8), r); CHECK(!a.on && a.why == Why::Day); }
  { Aerator a; a.update(4000, at(12), r); PondInput i = at(14); i.oxygenFitted = i.oxygenOk = true; i.oxygen = 3.9f;       // low oxygen by day
    a.update(5000, i, r); CHECK(a.on && a.why == Why::LowOxygen); i.oxygen = 4.5f; a.update(9000, i, r); CHECK(a.on);         // stays on until 5
    i.oxygen = 5.1f; a.update(9100, i, r); CHECK(!a.on && a.why == Why::OxygenGood); }
  { Aerator a; a.update(4000, at(12), r); PondInput i = at(14); i.oxygenFitted = i.oxygenOk = true; i.oxygen = 3.0f;       // minimum run
    a.update(5000, i, r); i.oxygen = 6; a.update(5600, i, r); CHECK(a.on && a.why == Why::MinimumRun); a.update(6801, i, r); CHECK(!a.on); }
  { Aerator a; PondInput i = at(4); i.oxygenFitted = i.oxygenOk = true; i.oxygen = 9; a.update(9000, i, r); CHECK(a.on); }   // probe cannot cancel dawn
  { Aerator a; PondInput i = at(23); i.oxygenFitted = i.oxygenOk = true; i.oxygen = 7; a.update(9000, i, r); CHECK(!a.on);  // but may save night power
    i.oxygenOk = false; a.update(9100, i, r); CHECK(a.on && a.why == Why::Night); }                                           // broken probe: back to hours
  { Aerator a; a.update(4000, at(23), r); a.byHand(Manual::Off, 4000); a.update(4001, at(23), r); CHECK(!a.on);               // "off" runs out in 2 h
    a.update(4000 + 7199, at(0, 59), r); CHECK(!a.on); a.update(4000 + 7201, at(1), r); CHECK(a.on); }
  { Aerator a; a.update(4000, at(12), r); a.byHand(Manual::On, 4000); a.update(4001, at(12), r); CHECK(a.on);
    a.byHand(Manual::Auto, 4100); a.update(4100, at(12), r); CHECK(!a.on); }                                                  // back to auto at once
  { Aerator a; uint32_t t = 0xFFFFFF00u; a.byHand(Manual::Off, t); a.update(t + 1000, at(12), r); CHECK(!a.on);               // seconds counter wraps
    a.update(t + 7300, at(23), r); CHECK(a.on); }
  CHECK(inWindow(0, 1320, 480)); CHECK(!inWindow(480, 1320, 480)); CHECK(!inWindow(5, 60, 60));
  CHECK(fabsf(oxygenFull(25) - 8.26f) < 0.02f); CHECK(fabsf(oxygenFull(30) - 7.56f) < 0.02f); CHECK(fabsf(oxygenFull(0) - 14.62f) < 0.03f);
  CHECK(fabsf(oxygenFromMillivolts(1600, 25, 1600, 25) - 8.26f) < 0.02f);                                                       // calibration point
  CHECK(fabsf(oxygenFromMillivolts(800, 25, 1600, 25) - 4.13f) < 0.02f); CHECK(isnan(oxygenFromMillivolts(800, 0, 300, 25)));
  CHECK(!temperatureOk(85.0f)); CHECK(!temperatureOk(-127)); CHECK(temperatureOk(31.5f));
  printf("aerator: %d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
