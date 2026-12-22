// Sound helpers. No Arduino code in here, so a normal computer can test it:
// see ../../test/test_wav.cpp
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

inline void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
inline void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
inline uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
inline uint16_t get16(const uint8_t *p) { return p[0] | p[1] << 8; }

// 44 byte header for 16 bit mono sound
inline void wavHeader(uint8_t h[44], uint32_t rate, uint32_t bytes) {
  memcpy(h, "RIFF", 4); put32(h + 4, 36 + bytes); memcpy(h + 8, "WAVEfmt ", 8);
  put32(h + 16, 16); put16(h + 20, 1); put16(h + 22, 1); put32(h + 24, rate); put32(h + 28, rate * 2);
  put16(h + 32, 2); put16(h + 34, 16); memcpy(h + 36, "data", 4); put32(h + 40, bytes);
}

struct WavInfo { uint32_t rate = 0, dataAt = 0, dataLen = 0; uint16_t channels = 0; };

// Only 16 bit PCM. Looks through the first n bytes.
inline bool wavParse(const uint8_t *b, size_t n, WavInfo &w) {
  if (n < 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) return false;
  size_t at = 12;
  while (at + 8 <= n) {
    const uint32_t len = get32(b + at + 4);
    if (!memcmp(b + at, "fmt ", 4)) {
      if (len < 16 || at + 24 > n || get16(b + at + 8) != 1 || get16(b + at + 22) != 16) return false;
      w.channels = get16(b + at + 10);
      w.rate = get32(b + at + 12);
    } else if (!memcmp(b + at, "data", 4)) {
      w.dataAt = at + 8;
      w.dataLen = len;
      return w.rate >= 8000 && w.rate <= 48000 && (w.channels == 1 || w.channels == 2);
    }
    if (len > 0x7FFFFFFF - at) return false;
    at += 8 + len + (len & 1);
  }
  return false;
}

// Microphone: 48 kHz, 32 bit in. 16 kHz, 16 bit out. Removes the constant offset on the way.
class MicFilter {
 public:
  // returns true when *out holds a new sample
  bool push(int32_t raw, int16_t *out) {
    sum_ += raw >> 12;
    if (++n_ < 3) return false;
    const float x = sum_ / 3.0f;
    sum_ = 0;
    n_ = 0;
    if (first_) { mean_ = x; first_ = false; }
    mean_ += (x - mean_) * 0.005f;
    const float y = x - mean_;
    *out = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
    return true;
  }

 private:
  int32_t sum_ = 0;
  int n_ = 0;
  float mean_ = 0;
  bool first_ = true;
};

inline float loudness(const int16_t *s, size_t n) {   // root mean square
  double t = 0;
  for (size_t i = 0; i < n; i++) t += (double)s[i] * s[i];
  return n ? (float)sqrt(t / n) : 0;
}
