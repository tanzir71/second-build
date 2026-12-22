// Which Bluetooth messages come from a tracker, and how long each tracker has been near.
// No Arduino code in here, so the same file runs in the test on a computer.
//
// The marks of each maker are the ones the open app AirGuard looks for. See the guide for the source.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace tags {

enum Kind : uint8_t { NONE = 0, AIRTAG, APPLE_OTHER, TILE, SAMSUNG, GOOGLE, CHIPOLO, PEBBLEBEE, KINDS };

// A Bluetooth message is a row of parts. Each part starts with its length, then its type.
// Returns the kind of tracker that sent it, or NONE.
inline Kind classify(const uint8_t *adv, size_t len) {
  Kind found = NONE;
  for (size_t i = 0; i + 1 < len;) {
    const size_t n = adv[i];                      // length of this part, type byte included
    if (n == 0 || i + 1 + n > len) break;         // the end, or a part that is cut off
    const uint8_t type = adv[i + 1];
    const uint8_t *d = adv + i + 2;
    const size_t dn = n - 1;
    // Apple: maker 0x004C, then 0x12 0x19. That is the message of the Find My network, sent while the
    // thing is away from its owner. Near its owner it sends 0x12 0x02 instead, which is nobody's business.
    if (type == 0xFF && dn >= 5 && d[0] == 0x4C && d[1] == 0x00 && d[2] == 0x12 && d[3] == 0x19)
      return (d[4] & 0x18) == 0x10 ? AIRTAG : APPLE_OTHER;
    if (type == 0x16 && dn >= 2) {                // data for one service, the service number first
      const uint16_t service = (uint16_t)(d[0] | d[1] << 8);
      if (service == 0xFEED && dn >= 4 && d[2] == 0x02 && d[3] == 0x00) return TILE;
      if (service == 0xFD5A && dn >= 3 && (d[2] & 0xF8) == 0x10) return SAMSUNG;
      if (service == 0xFEAA && dn >= 3 && (d[2] == 0x40 || d[2] == 0x41)) return GOOGLE;
      if (service == 0xFE33) found = CHIPOLO;
      if (service == 0xFA25) found = PEBBLEBEE;
    }
    if (type == 0x02 || type == 0x03) {           // a list of service numbers
      for (size_t k = 0; k + 1 < dn; k += 2) {
        const uint16_t service = (uint16_t)(d[k] | d[k + 1] << 8);
        if (service == 0xFE33) found = CHIPOLO;
        if (service == 0xFA25) found = PEBBLEBEE;
      }
    }
    i += 1 + n;
  }
  return found;
}

const int MAX_TAGS = 32;

struct Tag {
  uint8_t mac[6];
  Kind kind;
  int8_t rssi, best;          // signal now, and the strongest so far. Closer to 0 is stronger
  uint32_t first, last;       // seconds since the board started
  uint32_t lastMinute;
  uint16_t minutes;           // in how many different minutes it was heard
};

struct Table {
  Tag tag[MAX_TAGS];
  int count = 0;
  uint16_t flagAfterMin = 30;           // heard in this many minutes, and still here: flagged
  uint32_t nearS = 120;                 // "near" means heard in the last two minutes
  uint32_t forgetAfterS = 6 * 3600;     // not heard for this long: dropped from the list

  void clear() { count = 0; }

  void see(const uint8_t mac[6], Kind kind, int8_t rssi, uint32_t now) {
    if (kind == NONE || kind >= KINDS) return;
    Tag *t = nullptr;
    for (int i = 0; i < count && !t; i++) if (!memcmp(tag[i].mac, mac, 6)) t = &tag[i];
    if (!t) {
      if (count < MAX_TAGS) {
        t = &tag[count++];
      } else {                          // full: the one heard longest ago makes room
        t = &tag[0];
        for (int i = 1; i < count; i++) if (now - tag[i].last > now - t->last) t = &tag[i];
      }
      memcpy(t->mac, mac, 6);
      t->first = now;
      t->best = rssi;
      t->minutes = 1;
      t->lastMinute = now / 60;
    } else if (now / 60 != t->lastMinute) {
      t->lastMinute = now / 60;
      if (t->minutes < 0xFFFF) t->minutes++;
    }
    t->kind = kind;
    t->rssi = rssi;
    if (rssi > t->best) t->best = rssi;
    t->last = now;
  }

  // Call this now and then: drops the ones that have been gone for hours.
  void tidy(uint32_t now) {
    int kept = 0;
    for (int i = 0; i < count; i++) if (now - tag[i].last < forgetAfterS) tag[kept++] = tag[i];
    count = kept;
  }

  bool near(const Tag &t, uint32_t now) const { return now - t.last < nearS; }
  bool flagged(const Tag &t, uint32_t now) const { return near(t, now) && t.minutes >= flagAfterMin; }
  int nearCount(uint32_t now) const { int n = 0; for (int i = 0; i < count; i++) n += near(tag[i], now); return n; }
  int flaggedCount(uint32_t now) const { int n = 0; for (int i = 0; i < count; i++) n += flagged(tag[i], now); return n; }
};

}  // namespace tags
