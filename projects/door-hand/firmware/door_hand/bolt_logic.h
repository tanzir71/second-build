// How far the servo has to swing to slide the bolt. Tested in ../../test/test_bolt.cpp
//
// A pin on the servo's arm carries a flat link. The far end of the link hangs over the
// bolt's knob with one prong on each side and a gap between them. At rest the arm points
// straight across the bolt, and the gap is wide enough for the knob to slide its whole way
// by hand. To lock, the arm swings one way until a prong has pushed the knob home, then it
// goes back to rest. To unlock it swings the other way.
#pragma once
#include <math.h>

struct Linkage {
  float crank = 36;    // mm, servo shaft to the pin on the arm
  float travel = 30;   // mm, how far your bolt slides
  float knob = 10;     // mm, thickness of the knob where the prongs touch it
  float slack = 3;     // mm of air on each side of the knob, arm at rest
  float extra = 1;     // mm pushed past the end, so the bolt is fully home
};

inline float gapWidth(const Linkage &g) { return g.travel + g.knob + 2 * g.slack; }   // between the prongs
inline float stroke(const Linkage &g) { return g.travel + g.slack + g.extra; }        // link movement, each way
inline bool reaches(const Linkage &g) { return stroke(g) <= g.crank * 0.97f; }        // arm stays under 76 degrees
inline float swingAngle(const Linkage &g) {                                           // degrees from rest, each way
  return asinf(stroke(g) / g.crank) * 180.0f / (float)M_PI;
}
// Push along the bolt, in newtons, for a servo torque in newton metres, arm at `deg` from rest.
// It is weakest at the start of the push and grows towards the end, where a bolt is stiffest.
inline float pushForce(const Linkage &g, float torque, float deg) {
  return torque / (g.crank / 1000.0f * cosf(deg * (float)M_PI / 180.0f));
}
inline float weakestPush(const Linkage &g, float torque) {
  return pushForce(g, torque, asinf(g.slack / g.crank) * 180.0f / (float)M_PI);
}

struct BoltPlan {
  float rest = 135;        // servo degrees
  float lock = 135 + 71;   // rest plus swingAngle
  float unlock = 135 - 71;
  bool valid(float range = 270) const {
    return rest >= 0 && rest <= range && lock >= 0 && lock <= range && unlock >= 0 && unlock <= range &&
           (lock - rest) * (unlock - rest) < 0;   // rest has to be between the two
  }
};
