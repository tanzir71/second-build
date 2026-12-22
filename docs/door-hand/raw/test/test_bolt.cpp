// g++ -std=c++17 test_bolt.cpp -o t && ./t        (or: cl /std:c++17 /EHsc test_bolt.cpp)
#define _USE_MATH_DEFINES
#include <cstdio>
#include "../firmware/door_hand/bolt_logic.h"

static int bad = 0;
static void expect(bool good, const char *what) {
  if (!good) { printf("FAILED: %s\n", what); bad++; }
}

int main() {
  Linkage g;                                   // the common 6 inch tower bolt: 30 mm travel, 10 mm knob
  printf("gap between the prongs: %.0f mm\n", gapWidth(g));
  expect(gapWidth(g) == 46, "gap is travel + knob + slack on both sides");
  expect(stroke(g) == 34, "link moves travel + slack + extra");
  expect(reaches(g), "a 36 mm arm reaches a 30 mm bolt");
  printf("arm swing each way: %.1f degrees\n", swingAngle(g));
  expect(swingAngle(g) > 70 && swingAngle(g) < 72, "swing is about 71 degrees");

  BoltPlan p;
  expect(p.valid(), "the built-in plan is valid");
  expect(fabsf((p.lock - p.rest) - swingAngle(g)) < 1.5f, "the built-in plan matches the swing");
  expect(fabsf((p.rest - p.unlock) - swingAngle(g)) < 1.5f, "and the same the other way");
  expect(p.valid(180) == false, "it does not fit a 180 degree servo without new angles");
  p.rest = 90; p.lock = 161; p.unlock = 19;
  expect(p.valid(180), "a 180 degree servo works with rest at 90");
  p.rest = 10;
  expect(!p.valid(), "rest outside lock and unlock is refused");
  p = BoltPlan(); p.lock = 280;
  expect(!p.valid(), "an angle past the end of the servo is refused");

  // Force. DS3218 at 5 V: 19 kg cm = 1.86 N m when stalled. We count on half of that.
  const float ds3218 = 1.86f, mg996r = 0.92f;
  printf("push at the start: DS3218 %.0f N stalled, MG996R %.0f N stalled\n", weakestPush(g, ds3218), weakestPush(g, mg996r));
  expect(weakestPush(g, ds3218) / 2 >= 25, "DS3218 gives 25 N or more at half its stall torque");
  expect(weakestPush(g, mg996r) / 2 < 20, "MG996R is too weak to count on");
  expect(pushForce(g, ds3218, 70) > 2.5f * pushForce(g, ds3218, 5), "the push grows towards the end of the stroke");

  // Longer bolts need a longer arm, and a longer arm pushes less hard.
  Linkage far = g;
  far.travel = 40;
  expect(!reaches(far), "a 36 mm arm cannot do 40 mm of travel");
  far.crank = 46;
  expect(reaches(far), "a 46 mm arm can");
  expect(weakestPush(far, ds3218) < weakestPush(g, ds3218), "but it pushes less hard");

  printf("bolt: %s\n", bad ? "FAILED" : "all passed");
  return bad;
}
