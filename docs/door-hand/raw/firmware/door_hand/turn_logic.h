// How far the fork has to turn. Tested in ../../test/test_turn.cpp
//
// The bar on the hand wheel sits at 0 degrees when unlocked and 90 when locked
// (or the other way round). The fork rests at -45, where neither post can touch
// the bar anywhere on its way. To lock, the fork turns forward until its posts
// have pushed the bar to 90. To unlock it turns backward. Then it goes back to rest.
#pragma once
#include <math.h>

struct ForkShape {
  float postRadius = 14;   // mm, centre to post
  float postDiameter = 6;
  float barThickness = 8;
};

inline float contactAngle(const ForkShape &f) {   // angle between post and bar when they touch
  return asinf((f.barThickness / 2 + f.postDiameter / 2) / f.postRadius) * 180.0f / (float)M_PI;
}
inline float restClearance(const ForkShape &f, float bar) {  // mm of air between post and bar, fork at rest
  return f.postRadius * fabsf(sinf((-45.0f - bar) * (float)M_PI / 180.0f)) - f.barThickness / 2 - f.postDiameter / 2;
}
inline float driveAngle(const ForkShape &f, float turn = 90) {  // fork travel from rest, each way
  return 45.0f + turn - contactAngle(f);
}

struct TurnPlan {
  float rest = 135;        // servo degrees
  float lock = 135 + 108;  // rest plus driveAngle and 3 degrees to spare
  float unlock = 135 - 108;
  bool valid() const {
    return rest >= 0 && rest <= 270 && lock >= 0 && lock <= 270 && unlock >= 0 && unlock <= 270 &&
           (lock - rest) * (unlock - rest) < 0;   // rest has to be between the two
  }
};
