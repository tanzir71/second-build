// The rules of Blue Bridge, with nothing in them that needs a board: reading what Bluetooth sensors
// send, and the table of sensors. test/test_bridge.cpp runs them on a computer.
//
// Three formats are read: BTHome version 2 (the open one), and the two that the free firmwares for
// small Xiaomi thermometers send, known as "atc1441" and "pvvx custom".
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace bridge {

enum Kind : uint8_t { NONE, BTHOME, ATC, PVVX, LOCKED };     // LOCKED: BTHome with encryption on. We cannot read it

enum Has : uint16_t { TEMP = 1, HUM = 2, BATT = 4, VOLT = 8, PRESS = 16, LUX = 32, MOIST = 64, CO2 = 128, OPEN = 256, MOTION = 512 };

struct Reading {
  uint16_t has = 0;
  int32_t temp = 0;        // hundredths of a degree Celsius
  uint32_t hum = 0;        // hundredths of a percent
  uint8_t batt = 0;        // percent
  uint16_t mv = 0;         // battery, millivolts
  uint32_t press = 0;      // hundredths of a hectopascal
  uint32_t lux = 0;        // hundredths of a lux
  uint32_t moist = 0;      // hundredths of a percent
  uint16_t co2 = 0;        // parts per million
  bool open = false, motion = false;
};

// Finds the "service data" of one 16-bit number in a Bluetooth message. Gives the bytes after the number.
static inline const uint8_t *serviceData(const uint8_t *p, size_t n, uint16_t uuid, size_t &len) {
  size_t i = 0;
  while (i + 1 < n) {
    const size_t l = p[i];
    if (l == 0 || i + 1 + l > n) return nullptr;
    if (l >= 3 && p[i + 1] == 0x16 && (uint16_t)(p[i + 2] | p[i + 3] << 8) == uuid) { len = l - 3; return p + i + 4; }
    i += 1 + l;
  }
  return nullptr;
}

// How many bytes each BTHome object takes. 0: it says its own length. 255: we do not know it, and reading stops there.
// From the table of the BTHome project, read on 23 December 2026.
static inline uint8_t objectSize(uint8_t id) {
  static const uint8_t S[0x68] = {
      1, 1, 2, 2, 3, 3, 2, 2, 2, 1, 3, 3, 2, 2, 2, 1,                                   // 00
      1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,                                   // 10
      1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,                                   // 20
      255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 1, 255, 2, 2, 4, 2,             // 30
      2, 2, 3, 2, 2, 2, 1, 2, 2, 2, 2, 3, 4, 4, 4, 4,                                   // 40
      4, 2, 2, 0, 0, 4, 2, 1, 1, 1, 2, 4, 4, 2, 2, 2,                                   // 50
      1, 2, 4, 4, 1, 1, 2, 1};                                                          // 60
  if (id < 0x68) return S[id];
  return id == 0xF0 ? 2 : id == 0xF1 ? 4 : id == 0xF2 ? 3 : 255;
}

static inline uint32_t le(const uint8_t *p, int n) { uint32_t v = 0; for (int i = n - 1; i >= 0; i--) v = v << 8 | p[i]; return v; }

static inline Kind readBtHome(const uint8_t *d, size_t n, Reading &r) {
  if (n < 1 || (d[0] >> 5) != 2) return NONE;                 // version 2 only
  if (d[0] & 1) return LOCKED;
  size_t i = 1;
  while (i < n) {
    const uint8_t id = d[i++];
    size_t size = objectSize(id);
    if (size == 255) break;
    if (size == 0) { if (i >= n) break; size = d[i++]; }      // text and raw data carry their own length
    if (i + size > n) break;                                  // cut short
    const uint8_t *v = d + i;
    switch (id) {
      case 0x01: r.batt = v[0] > 100 ? 100 : v[0]; r.has |= BATT; break;
      case 0x02: r.temp = (int16_t)le(v, 2); r.has |= TEMP; break;
      case 0x45: r.temp = (int16_t)le(v, 2) * 10; r.has |= TEMP; break;
      case 0x57: r.temp = (int8_t)v[0] * 100; r.has |= TEMP; break;
      case 0x58: r.temp = (int8_t)v[0] * 35; r.has |= TEMP; break;
      case 0x03: r.hum = le(v, 2); r.has |= HUM; break;
      case 0x2E: r.hum = v[0] * 100u; r.has |= HUM; break;
      case 0x0C: r.mv = (uint16_t)le(v, 2); r.has |= VOLT; break;
      case 0x4A: { const uint32_t mv = le(v, 2) * 100; r.mv = mv > 65535 ? 65535 : (uint16_t)mv; r.has |= VOLT; break; }
      case 0x04: r.press = le(v, 3); r.has |= PRESS; break;
      case 0x05: r.lux = le(v, 3); r.has |= LUX; break;
      case 0x14: r.moist = le(v, 2); r.has |= MOIST; break;
      case 0x2F: r.moist = v[0] * 100u; r.has |= MOIST; break;
      case 0x12: r.co2 = (uint16_t)le(v, 2); r.has |= CO2; break;
      case 0x11: case 0x1A: case 0x2D: r.open = v[0] != 0; r.has |= OPEN; break;       // opening, door, window
      case 0x21: r.motion = v[0] != 0; r.has |= MOTION; break;
      default: break;                                         // an object we know the size of but do not show
    }
    i += size;
  }
  return r.has ? BTHOME : NONE;
}

// A thermometer does not say 300 degrees. The number 0x181A is not ours alone, so what does not look like a reading is left out.
static inline bool sane(int32_t temp, uint32_t hum, unsigned batt, unsigned mv) {
  return temp >= -4000 && temp <= 8500 && hum <= 10000 && batt <= 100 && mv >= 1000 && mv <= 4000;
}

// Reads one Bluetooth message. NONE when it is not from a sensor we know.
static inline Kind read(const uint8_t *p, size_t n, Reading &r) {
  r = Reading();
  size_t len = 0;
  const uint8_t *d = serviceData(p, n, 0xFCD2, len);
  if (d) return readBtHome(d, len, r);
  d = serviceData(p, n, 0x181A, len);
  if (!d) return NONE;
  if (len == 13) {                                            // atc1441: address, then the values with the high byte first
    const int32_t temp = (int16_t)(d[6] << 8 | d[7]) * 10;
    const unsigned mv = d[10] << 8 | d[11];
    if (!sane(temp, d[8] * 100u, d[9], mv)) return NONE;
    r.temp = temp; r.hum = d[8] * 100u; r.batt = d[9]; r.mv = (uint16_t)mv;
    r.has = TEMP | HUM | BATT | VOLT;
    return ATC;
  }
  if (len == 15) {                                            // pvvx custom: address, then the values with the low byte first
    const int32_t temp = (int16_t)le(d + 6, 2);
    const uint32_t hum = le(d + 8, 2);
    const unsigned mv = le(d + 10, 2);
    if (!sane(temp, hum, d[12], mv)) return NONE;
    r.temp = temp; r.hum = hum; r.mv = (uint16_t)mv; r.batt = d[12];
    r.has = TEMP | HUM | BATT | VOLT;
    return PVVX;
  }
  return NONE;
}

// ---------------------------------------------------------------- the table of sensors
const int MAX_SENSORS = 16;
const uint32_t STALE = 3600;         // a sensor not heard for this many seconds may lose its place to a new one

struct Sensor {
  uint8_t mac[6];
  Kind kind;
  Reading r;
  int8_t rssi;
  uint32_t heard, count;
  bool fresh;                        // has a value that was not sent on yet
  bool announced;                    // was described to the broker in this connection
  uint32_t sentAt;                   // when its values last went to the broker
};

struct Table {
  Sensor s[MAX_SENSORS];
  int count = 0;

  int find(const uint8_t *mac) const {
    for (int i = 0; i < count; i++)
      if (!memcmp(s[i].mac, mac, 6)) return i;
    return -1;
  }

  // Takes a reading in. Gives the place in the table, or -1 when the table is full of sensors that are all still there.
  int note(const uint8_t *mac, Kind kind, const Reading &r, int rssi, uint32_t now) {
    int i = find(mac);
    if (i < 0) {
      if (count < MAX_SENSORS) i = count++;
      else {
        for (int k = 0; k < count; k++)
          if (now - s[k].heard >= STALE && (i < 0 || now - s[k].heard > now - s[i].heard)) i = k;
        if (i < 0) return -1;
      }
      s[i] = Sensor();
      memcpy(s[i].mac, mac, 6);
    }
    Sensor &t = s[i];
    t.kind = kind;
    if (r.has & TEMP) t.r.temp = r.temp;
    if (r.has & HUM) t.r.hum = r.hum;
    if (r.has & BATT) t.r.batt = r.batt;
    if (r.has & VOLT) t.r.mv = r.mv;
    if (r.has & PRESS) t.r.press = r.press;
    if (r.has & LUX) t.r.lux = r.lux;
    if (r.has & MOIST) t.r.moist = r.moist;
    if (r.has & CO2) t.r.co2 = r.co2;
    if (r.has & OPEN) t.r.open = r.open;
    if (r.has & MOTION) t.r.motion = r.motion;
    t.r.has |= r.has;
    t.rssi = (int8_t)(rssi < -127 ? -127 : rssi > 20 ? 20 : rssi);
    t.heard = now;
    t.count++;
    t.fresh = true;
    return i;
  }

  bool forget(const uint8_t *mac) {
    const int i = find(mac);
    if (i < 0) return false;
    memmove(s + i, s + i + 1, sizeof(Sensor) * (count - i - 1));
    count--;
    return true;
  }
};

// Sensors a person asked not to see, such as a neighbour's. When it is full, the oldest entry gives way.
const int MAX_HIDDEN = 16;
struct Hidden {
  uint8_t mac[MAX_HIDDEN][6];
  uint8_t count = 0;
  bool has(const uint8_t *m) const {
    for (int i = 0; i < count; i++)
      if (!memcmp(mac[i], m, 6)) return true;
    return false;
  }
  void add(const uint8_t *m) {
    if (has(m)) return;
    if (count == MAX_HIDDEN) { memmove(mac[0], mac[1], 6 * (MAX_HIDDEN - 1)); count--; }
    memcpy(mac[count++], m, 6);
  }
  bool sound() const { return count <= MAX_HIDDEN; }
};

// "a4c138123456", the way a sensor is named in web addresses and topics.
static inline void macText(const uint8_t *mac, char out[13]) { snprintf(out, 13, "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]); }

// Reads it back, with or without colons. False when it is not twelve hex digits.
static inline bool macFrom(const char *t, uint8_t mac[6]) {
  int n = 0;
  uint8_t out[6] = {0};
  for (; t && *t; t++) {
    if (*t == ':' || *t == '-') continue;
    const int v = *t >= '0' && *t <= '9' ? *t - '0' : *t >= 'a' && *t <= 'f' ? *t - 'a' + 10 : *t >= 'A' && *t <= 'F' ? *t - 'A' + 10 : -1;
    if (v < 0 || n >= 12) return false;
    out[n / 2] = (uint8_t)(out[n / 2] << 4 | v);
    n++;
  }
  if (n != 12) return false;
  memcpy(mac, out, 6);
  return true;
}

// A name a person gave: up to 20 letters, no quotes and nothing that breaks a line of JSON.
static inline bool nameOk(const char *t) {
  size_t n = 0;
  for (; t && t[n]; n++)
    if ((unsigned char)t[n] < 0x20 || t[n] == '"' || t[n] == '\\' || t[n] == '<' || t[n] == '>' || t[n] == '&' || n >= 20) return false;
  return n > 0;
}

}  // namespace bridge
