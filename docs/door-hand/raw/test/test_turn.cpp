// g++ -std=c++17 test_turn.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include "../firmware/door_hand/turn_logic.h"
int main() {
  int bad = 0;
  ForkShape f;
  float least = 99;
  for (int bar = 0; bar <= 90; bar++) least = fminf(least, restClearance(f, bar));
  printf("air between fork and bar at rest, whole turn: %.1f mm\n", least);
  bad += least < 2;
  printf("fork travel needed each way: %.0f degrees, planned 108\n", driveAngle(f));
  bad += driveAngle(f) > 108 || driveAngle(f) < 100;
  TurnPlan p;
  bad += !p.valid();
  p.rest = 10; bad += p.valid();                       // unlock would be outside the servo's range side
  p = TurnPlan(); p.lock = 280; bad += p.valid();
  f.barThickness = 14;                                 // too thick: the wheel would touch the resting fork
  bad += restClearance(f, 0) > 0.5f;
  printf("turn: %s\n", bad ? "FAILED" : "all passed");
  return bad;
}
