// Small driver for the DS3231 clock module. It keeps local time, set from your phone.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <time.h>

namespace pondclock {
static const uint8_t ADDR = 0x68;
inline uint8_t bcd(int v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
inline int dec(uint8_t b) { return (b >> 4) * 10 + (b & 15); }

inline bool readRegs(uint8_t reg, uint8_t *buf, size_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(ADDR, (uint8_t)n) != n) return false;
  for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

// False when the module is missing, or when it lost power and its time cannot be trusted.
inline bool read(struct tm &t) {
  uint8_t s, r[7];
  if (!readRegs(0x0F, &s, 1) || (s & 0x80)) return false;
  if (!readRegs(0x00, r, 7)) return false;
  memset(&t, 0, sizeof t);
  t.tm_sec = dec(r[0] & 0x7F);
  t.tm_min = dec(r[1] & 0x7F);
  t.tm_hour = dec(r[2] & 0x3F);
  t.tm_mday = dec(r[4] & 0x3F);
  t.tm_mon = dec(r[5] & 0x1F) - 1;
  t.tm_year = dec(r[6]) + 100;
  return t.tm_mon >= 0 && t.tm_mon < 12 && t.tm_mday >= 1 && t.tm_mday <= 31 && t.tm_hour < 24 && t.tm_min < 60;
}

inline bool write(int year, int month, int day, int hour, int minute, int second) {
  Wire.beginTransmission(ADDR);
  Wire.write((uint8_t)0x00);
  Wire.write(bcd(second));
  Wire.write(bcd(minute));
  Wire.write(bcd(hour));
  Wire.write((uint8_t)1);
  Wire.write(bcd(day));
  Wire.write(bcd(month));
  Wire.write(bcd(year % 100));
  if (Wire.endTransmission() != 0) return false;
  uint8_t s;
  if (!readRegs(0x0F, &s, 1)) return false;
  Wire.beginTransmission(ADDR);
  Wire.write((uint8_t)0x0F);
  Wire.write((uint8_t)(s & 0x7F));  // clear "the clock stopped"
  return Wire.endTransmission() == 0;
}
}  // namespace pondclock
