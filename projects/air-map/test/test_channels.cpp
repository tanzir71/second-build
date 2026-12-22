// Checks the sums of Air Map on a computer.
//   g++ -std=c++17 test_channels.cpp -o test_channels && ./test_channels
#include <cstdio>
#include <cstdlib>

#include "../firmware/air_map/channel_logic.h"

using namespace air;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

int main() {
  // a network is 22 MHz wide and channels are 5 MHz apart
  CHECK(overlap(0) == 100 && overlap(1) == 77 && overlap(2) == 54 && overlap(3) == 31 && overlap(4) == 9);
  CHECK(overlap(5) == 0 && overlap(6) == 0 && overlap(12) == 0);
  for (int d = 0; d <= 12; d++) CHECK(overlap(d) == overlap(-d));
  // channels 1, 6 and 11 do not touch each other
  CHECK(overlap(6 - 1) == 0 && overlap(11 - 6) == 0 && overlap(11 - 1) == 0);

  // strong networks count more, and never less than a little
  CHECK(weight(-20) == 100 && weight(-35) == 100 && weight(-92) == 5 && weight(-100) == 5);
  for (int r = -100; r < -20; r++) CHECK(weight(r) <= weight(r + 1));
  CHECK(weight(-60) > 50 && weight(-60) < 65);

  Map m;
  {  // empty air: every channel is free and you are told to stay
    m.fill(nullptr, 0);
    for (int c = 1; c <= CHANNELS; c++) CHECK(m.score[c] == 0 && m.count[c] == 0);
    CHECK(m.best() == 1 && m.best(6) == 6 && m.best(11) == 11);
    CHECK(!m.worthMoving(6) && !m.worthMoving(3));
  }
  {  // one strong neighbour on channel 6
    const Net nets[] = {{6, -40}};
    m.fill(nets, 1);
    CHECK(m.count[6] == 1 && m.score[6] == weight(-40));
    CHECK(m.score[1] == 0 && m.score[11] == 0 && m.score[5] == m.score[7] && m.score[5] > m.score[4]);
    CHECK(m.best() == 1 && m.best(11) == 11 && m.best(6) == 1);
    CHECK(m.worthMoving(6) && !m.worthMoving(1) && !m.worthMoving(11));
  }
  {  // a block of flats: 1 and 6 are full, 11 has one weak network
    const Net nets[] = {{1, -50}, {1, -62}, {1, -70}, {6, -45}, {6, -55}, {6, -66}, {6, -80}, {11, -85}, {3, -60}};
    m.fill(nets, 9);
    CHECK(m.count[1] == 3 && m.count[6] == 4 && m.count[11] == 1 && m.count[3] == 1);
    CHECK(m.best() == 11 && m.best(1) == 11 && m.best(6) == 11);
    CHECK(m.worthMoving(1) && m.worthMoving(6) && !m.worthMoving(11));
    CHECK(m.score[3] > m.score[11]);        // the network on 3 spoils 1 to 7, and leaves 11 alone
  }
  {  // your own network is left out of the count
    const Net nets[] = {{6, -30}, {1, -70}, {11, -70}};
    m.fill(nets, 3);
    CHECK(m.best(6) != 6);                  // counted: it looks as if 6 were the worst
    m.fill(nets, 3, 0);
    CHECK(m.count[6] == 0 && m.score[6] == 0 && m.best(6) == 6 && !m.worthMoving(6));
  }
  {  // a small difference is not worth a move
    const Net nets[] = {{1, -80}, {6, -78}};
    m.fill(nets, 2);
    CHECK(m.best(6) == 11);
    CHECK(!m.worthMoving(6));               // 6 has one faint neighbour. Leave it
    const Net loud[] = {{6, -40}, {6, -45}, {1, -80}};
    m.fill(loud, 3);
    CHECK(m.worthMoving(6) && m.best(6) == 11);
  }
  {  // channels outside 1 to 14 are ignored, and 14 only touches the top end
    const Net nets[] = {{0, -30}, {36, -30}, {200, -30}, {14, -30}};
    m.fill(nets, 4);
    CHECK(m.score[1] == 0 && m.score[9] == 0 && m.score[13] == overlap(1) && m.score[11] == overlap(3));
  }
  {  // random air: the pick is always one of 1, 6, 11 and never louder than the other two
    srand(11);
    for (int round = 0; round < 500; round++) {
      Net nets[MAX_NETS];
      const int n = rand() % (MAX_NETS + 1);
      for (int i = 0; i < n; i++) nets[i] = {(uint8_t)(1 + rand() % 13), (int8_t)(-30 - rand() % 65)};
      m.fill(nets, n);
      const int now = 1 + rand() % 13, b = m.best(now);
      CHECK(b == 1 || b == 6 || b == 11);
      CHECK(m.score[b] <= m.score[1] && m.score[b] <= m.score[6] && m.score[b] <= m.score[11]);
      if (m.worthMoving(now)) CHECK(m.score[b] < m.score[now]);
      int total = 0;
      for (int c = 1; c <= CHANNELS; c++) total += m.count[c];
      CHECK(total == n);
    }
  }
  if (failed) { printf("channels: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("channels: all %d checks passed\n", checks);
  return 0;
}
