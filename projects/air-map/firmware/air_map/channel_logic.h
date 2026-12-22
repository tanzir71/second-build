// How crowded is each Wi-Fi channel, and which one should your router use?
// No Arduino code in here, so the same file runs in the test on a computer.
//
// 2.4 GHz Wi-Fi has channels 1 to 13, 5 MHz apart, and a network is about 22 MHz wide. So a
// network on channel 6 also fills most of 5 and 7, half of 4 and 8, and a little of 2, 3, 9 and 10.
// Only 1, 6 and 11 do not touch each other. That is why routers should sit on one of those three.
#pragma once
#include <stdint.h>

namespace air {

const int CHANNELS = 13;
const int MAX_NETS = 40;

struct Net { uint8_t channel; int8_t rssi; };      // rssi: signal in dBm. -40 is next to you, -90 is far away

// How much of a network `apart` channels away lands on you: 100, 77, 55, 32, 9, then nothing. In percent.
inline int overlap(int apart) {
  if (apart < 0) apart = -apart;
  const int v = (22 - 5 * apart) * 100 / 22;
  return v > 0 ? v : 0;
}

// How much a network counts: 100 at -35 dBm or stronger, 5 at -92 or weaker, a straight line in between.
inline int weight(int rssi) {
  if (rssi >= -35) return 100;
  if (rssi <= -92) return 5;
  return 5 + (rssi + 92) * 95 / 57;
}

struct Map {
  int score[CHANNELS + 1];     // index 1 to 13. 0 means nobody is near that channel
  int count[CHANNELS + 1];     // networks that sit exactly on that channel

  // `skip` is the place in the list of your own network, or -1. Your own network does not disturb itself.
  void fill(const Net *nets, int n, int skip = -1) {
    for (int c = 0; c <= CHANNELS; c++) score[c] = count[c] = 0;
    for (int i = 0; i < n; i++) {
      const int ch = nets[i].channel;
      if (ch < 1 || ch > 14 || i == skip) continue;
      if (ch <= CHANNELS) count[ch]++;
      for (int c = 1; c <= CHANNELS; c++) score[c] += weight(nets[i].rssi) * overlap(c - ch) / 100;
    }
  }
  // The quietest of 1, 6 and 11. When two are equally quiet, `now` wins, so you are not told to move for nothing.
  int best(int now = 0) const {
    int pick = 1;
    if (score[6] < score[pick]) pick = 6;
    if (score[11] < score[pick]) pick = 11;
    if ((now == 1 || now == 6 || now == 11) && score[now] <= score[pick]) pick = now;
    return pick;
  }
  // Is a move worth it? Only when the best channel is clearly quieter than the one you are on.
  bool worthMoving(int now) const {
    if (now < 1 || now > CHANNELS) return false;
    const int b = best(now);
    return b != now && score[now] - score[b] >= 30 && score[b] * 4 <= score[now] * 3;
  }
};

}  // namespace air
