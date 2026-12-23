// g++ -std=c++17 test_wav.cpp -o /tmp/t && /tmp/t
#define _USE_MATH_DEFINES   // for M_PI with Microsoft's compiler
#include <cstdio>
#include <vector>
#include "../firmware/ask_box/wav.h"
static int fails = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
int main() {
  uint8_t h[80] = {};
  WavInfo w;
  wavHeader(h, 16000, 32000);
  CHECK(wavParse(h, 44, w) && w.rate == 16000 && w.dataAt == 44 && w.dataLen == 32000 && w.channels == 1);
  uint8_t x[80] = {};                                                       // an extra chunk before the sound
  memcpy(x, h, 36); memcpy(x + 36, "LIST", 4); put32(x + 40, 5); memcpy(x + 50, "data", 4); put32(x + 54, 10);
  CHECK(wavParse(x, 80, w) && w.dataAt == 58 && w.dataLen == 10);
  put32(x + 40, 0xFFFFFFF0u); CHECK(!wavParse(x, 80, w));
  CHECK(!wavParse(h, 20, w)); CHECK(!wavParse((const uint8_t *)"{\"error\":1}....", 14, w));
  put16(h + 34, 8); CHECK(!wavParse(h, 44, w));
  for (double hz : {300.0, 1000.0, 3000.0}) {                               // speech passes, constant offset goes
    MicFilter f; std::vector<int16_t> out; int16_t s;
    for (int i = 0; i < 48000; i++) if (f.push((int32_t)((8000 * sin(2 * M_PI * hz * i / 48000) + 5000) * 4096), &s)) out.push_back(s);
    CHECK(out.size() == 16000);
    const float r = loudness(out.data() + 4000, 12000); double mean = 0; for (int i = 4000; i < 16000; i++) mean += out[i]; mean /= 12000;
    printf("%5.0f Hz: loudness %.0f of 5657, offset %.1f\n", hz, r, mean);
    CHECK(r > 4700 && r < 5700); CHECK(fabs(mean) < 40);
  }
  { MicFilter f; int16_t s = 0; for (int i = 0; i < 3000; i++) f.push(i % 600 < 300 ? INT32_MAX : INT32_MIN, &s); }
  { std::vector<int16_t> q(1000, 0); CHECK(loudness(q.data(), 1000) == 0); CHECK(loudness(q.data(), 0) == 0); }
  printf("wav: %d checks, %d failed\n", checks, fails);
  return fails ? 1 : 0;
}
