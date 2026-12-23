// Makes test/state.json: a made-up week of tests, marked by the board's own rules.
//   g++ -std=c++17 make_state.cpp -o make_state && ./make_state > state.json
// The line in this story is slow for three and a half hours every day, and was gone once for an hour and a half.
// tools/mock.mjs puts the time of today in the place of "NOW".
#include <cstdio>

#include "../firmware/speed_log/speed_logic.h"

using namespace speedlog;

int main() {
  static Log log;
  const uint32_t NOW = 1798000000, EVERY = 1800, NEWEST = 600;      // the newest test was ten minutes ago
  const int STREAMS = 4, SLOW_BELOW = 50;
  uint32_t seed = 20261223;
  auto dice = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
  for (int i = MAX_TESTS - 1; i >= 0; i--) {
    const uint32_t age = NEWEST + (uint32_t)i * EVERY, inDay = age % 86400;
    Test t = {0, 0, 0, GOOD};
    if (age > 50 * 3600 && age < 52 * 3600) { t.what = NO_ANSWER; t.ms = 255; }                 // the line was gone
    else if (i == 201) { t.what = CUT_OFF; t.ms = 14; }
    else if (inDay >= 2 * 3600 && inDay < 5 * 3600 + 1800) { t.speed = (uint16_t)(300 + dice(220)); t.ms = (uint8_t)(25 + dice(20)); }   // the slow hours
    else { t.speed = (uint16_t)(1250 + dice(250)); t.ms = (uint8_t)(9 + dice(3)); }
    if (i == 0) { t.speed = 1380; t.ms = 9; }
    log.add(t, 0, NOW - age);
  }
  const uint16_t usual = log.usual();
  const Summary d = log.since(NOW - 86400, SLOW_BELOW);
  Plan plan;
  printf("{\"now\":\"NOW\",\"up\":777600,\"every\":%u,\"bytes\":%u,\"streams\":%d,\"aday\":%u,\"slow\":%d,\"server\":\"speed.cloudflare.com\",\"next\":%u,\"used\":212400,\n",
         plan.every, plan.bytes, plan.streams, plan.aDay(), SLOW_BELOW, EVERY - NEWEST);
  printf("\"usual\":%u,\"limit\":%u,\"day\":[%u,%u,%u,%u,%u,%u,%u],\n\"tests\":[", usual, limit(log.list[log.count - 1].ms, STREAMS), d.tests, d.good, d.failed, d.slow, d.best, d.worst, d.middle);
  for (int i = 0; i < log.count; i++) {
    const Test &t = log.list[i];
    printf("%s%s[\"NOW-%u\",%u,%u,%u,%d]", i ? "," : "", i % 6 == 0 ? "\n" : "", NOW - t.at, t.speed, t.ms, t.what, (int)mark(t, usual, SLOW_BELOW, STREAMS));
  }
  printf("]}\n");
  return 0;
}
