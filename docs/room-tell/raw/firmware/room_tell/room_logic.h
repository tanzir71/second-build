// The rules of Room Tell, with nothing in them that needs a board: the list of things to follow, what
// the boards tell each other, and deciding which room a thing is in. test/test_room.cpp runs them on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace rooms {

const int MAX_THINGS = 8, MAX_ROOMS = 8, MAX_NEAR = 8, NAME = 16;     // a name is up to 15 letters
const uint32_t FRESH = 45;          // what a room said longer ago than this, in seconds, does not count
const uint32_t AWAY_AFTER = 180;    // no room has heard the thing for this long: it is away
const uint32_t ROOM_GONE = 90;      // a board that was silent for this long is taken off the list of rooms
const uint32_t NEAR_FOR = 30;       // how long a thing stays on the list "near this board now"
const int MARGIN = 6;               // another room has to hear the thing this much louder before it "moves"

static inline bool nameOk(const char *t) {
  size_t n = 0;
  for (; t && t[n]; n++)
    if ((unsigned char)t[n] < 0x20 || (unsigned char)t[n] > 0x7e || t[n] == '"' || t[n] == '\\' || t[n] == '<' || t[n] == '>' || t[n] == '&' || n >= NAME - 1) return false;
  return n > 0 && t[0] != ' ' && t[n - 1] != ' ';
}

static inline void macText(const uint8_t *mac, char out[13]) { snprintf(out, 13, "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]); }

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

// The name a board answers to on the network: "roomtell" when new, then "roomtell-kitchen".
static inline void hostFor(const char *room, bool named, char *out, size_t cap) {
  size_t n = (size_t)snprintf(out, cap, "roomtell");
  if (!named) return;
  bool dash = true;                                  // one dash between the two parts, and one for every run of other signs
  size_t start = n;
  for (const char *c = room; *c && n + 2 < cap; c++) {
    const char l = *c >= 'A' && *c <= 'Z' ? (char)(*c + 32) : *c;
    if ((l >= 'a' && l <= 'z') || (l >= '0' && l <= '9')) { if (dash) out[n++] = '-'; out[n++] = l; dash = false; }
    else dash = true;
  }
  out[n] = 0;
  (void)start;
}

// Does this Bluetooth address stay the same? Phones change theirs every few minutes, and cannot be followed.
// A fixed address is a "public" one, or a "random" one whose first two bits are both 1.
static inline bool stable(const uint8_t *mac, bool randomAddress) { return !randomAddress || (mac[0] >> 6) == 3; }

// ---------------------------------------------------------------- the list of things
struct Thing {
  uint8_t mac[6];
  char name[NAME];
  uint16_t version;      // goes up by one with every change. Between two boards, the higher one wins
  bool gone;             // forgotten. The entry stays for a while, so that the other boards hear about it
};

struct Things {
  Thing t[MAX_THINGS];
  uint8_t count = 0;

  int find(const uint8_t *mac) const {
    for (int i = 0; i < count; i++)
      if (!memcmp(t[i].mac, mac, 6)) return i;
    return -1;
  }
  int live() const { int n = 0; for (int i = 0; i < count; i++) n += !t[i].gone; return n; }

  // A place for a new thing: a free one, or one of a thing that was forgotten. -1 when all are in use.
  int place() {
    if (count < MAX_THINGS) return count++;
    for (int i = 0; i < count; i++)
      if (t[i].gone) return i;
    return -1;
  }

  // Adds a thing, or gives a known one a new name. The place in the list, or -1.
  int put(const uint8_t *mac, const char *name) {
    if (!nameOk(name)) return -1;
    int i = find(mac);
    uint16_t version = 1;
    if (i >= 0) { if (t[i].version == 65535) return -1; version = (uint16_t)(t[i].version + 1); }
    else if ((i = place()) < 0) return -1;
    memcpy(t[i].mac, mac, 6);
    memset(t[i].name, 0, NAME);
    strncpy(t[i].name, name, NAME - 1);
    t[i].version = version;
    t[i].gone = false;
    return i;
  }

  bool forget(const uint8_t *mac) {
    const int i = find(mac);
    if (i < 0 || t[i].gone || t[i].version == 65535) return false;
    t[i].version++;
    t[i].gone = true;
    return true;
  }

  // What another board says about a thing. The place in the list when it changed ours, or -1.
  int merge(const Thing &o) {
    if (!o.gone && !nameOk(o.name)) return -1;
    int i = find(o.mac);
    if (i >= 0) { if (o.version <= t[i].version) return -1; }
    else {
      if (o.gone) return -1;                       // a thing we never knew was forgotten: nothing to do
      if ((i = place()) < 0) return -1;
    }
    memcpy(t[i].mac, o.mac, 6);
    memset(t[i].name, 0, NAME);
    strncpy(t[i].name, o.gone ? "" : o.name, NAME - 1);
    t[i].version = o.version;
    t[i].gone = o.gone;
    return i;
  }

  // A list read from storage: is every part of it something the rules above could have made?
  bool sound() const {
    if (count > MAX_THINGS) return false;
    for (int i = 0; i < count; i++) {
      if (!t[i].gone && (t[i].name[NAME - 1] || !nameOk(t[i].name))) return false;
      for (int k = 0; k < i; k++)
        if (!memcmp(t[i].mac, t[k].mac, 6)) return false;
    }
    return true;
  }
};

// ---------------------------------------------------------------- who hears what, and the decision
struct Sight { bool has; int16_t rssi8; uint32_t at; };       // rssi8: the signal times 8, so that smoothing keeps its fractions
struct Where { bool ever; int8_t room; uint32_t since, lastAny; };   // room -1: away

struct Near { uint8_t mac[6]; int8_t rssi; bool fixed; uint32_t at; char name[NAME]; };

struct House {
  Things things;
  char room[MAX_ROOMS][NAME];          // room 0 is this board
  bool roomUsed[MAX_ROOMS];
  uint32_t roomHeard[MAX_ROOMS];
  Sight seen[MAX_THINGS][MAX_ROOMS];
  Where where[MAX_THINGS];
  Near near[MAX_NEAR];
  int nearCount = 0;
  bool sameName = false;               // another board says it is the same room as this one
  int lastFrom = -1;                   // the room of the last message that was taken in
  uint32_t sameNameAt = 0;

  House() {
    memset(room, 0, sizeof room);
    memset(roomUsed, 0, sizeof roomUsed);
    memset(roomHeard, 0, sizeof roomHeard);
    memset(seen, 0, sizeof seen);
    memset(where, 0, sizeof where);
    roomUsed[0] = true;
    strcpy(room[0], "Room");
  }

  bool setRoom(const char *name) {
    if (!nameOk(name)) return false;
    memset(room[0], 0, NAME);
    strncpy(room[0], name, NAME - 1);
    return true;
  }

  void clearThing(int i) { memset(seen[i], 0, sizeof seen[i]); memset(&where[i], 0, sizeof where[i]); }

  int put(const uint8_t *mac, const char *name) {
    const bool fresh = things.find(mac) < 0 || things.t[things.find(mac)].gone;
    const int i = things.put(mac, name);
    if (i >= 0 && fresh) clearThing(i);
    for (int k = 0; i >= 0 && k < nearCount; k++)             // it is ours now, so it leaves the list of strangers
      if (!memcmp(near[k].mac, mac, 6)) { near[k] = near[--nearCount]; break; }
    return i;
  }
  bool forget(const uint8_t *mac) {
    const int i = things.find(mac);
    if (!things.forget(mac)) return false;
    clearThing(i);
    return true;
  }

  // The place of a room by its name, made if it is new. -1 when the list of rooms is full.
  int roomOf(const char *name, uint32_t now) {
    int free = -1;
    for (int r = 1; r < MAX_ROOMS; r++) {
      if (roomUsed[r] && !strcmp(room[r], name)) { roomHeard[r] = now; return r; }
      if (!roomUsed[r] && free < 0) free = r;
    }
    if (free < 0) return -1;
    roomUsed[free] = true;
    memset(room[free], 0, NAME);
    strncpy(room[free], name, NAME - 1);
    roomHeard[free] = now;
    for (int i = 0; i < MAX_THINGS; i++) seen[i][free].has = false;
    return free;
  }

  // This board heard one of its things.
  void hear(int thing, int rssi, uint32_t now) {
    Sight &s = seen[thing][0];
    if (!s.has || now - s.at > FRESH) s.rssi8 = (int16_t)(rssi * 8);
    else s.rssi8 = (int16_t)((s.rssi8 * 3 + rssi * 8) / 4);  // three parts old, one part new
    s.has = true;
    s.at = now;
  }

  // This board heard a Bluetooth message. The place of the thing when it is one of ours, else -1.
  int heard(const uint8_t *mac, int rssi, bool randomAddress, const char *name, uint32_t now) {
    const int i = things.find(mac);
    if (i >= 0 && !things.t[i].gone) { hear(i, rssi, now); return i; }
    int k = 0;
    for (; k < nearCount; k++)
      if (!memcmp(near[k].mac, mac, 6)) break;
    if (k == nearCount) {
      if (nearCount < MAX_NEAR) nearCount++;
      else {
        k = 0;
        for (int j = 1; j < MAX_NEAR; j++)                     // the one heard longest ago gives way, if it is old or weaker
          if (near[j].at < near[k].at) k = j;
        if (now - near[k].at < NEAR_FOR && near[k].rssi >= rssi) return -1;
      }
      memset(&near[k], 0, sizeof(Near));
      memcpy(near[k].mac, mac, 6);
    }
    near[k].rssi = (int8_t)(rssi < -127 ? -127 : rssi > 20 ? 20 : rssi);
    near[k].fixed = stable(mac, randomAddress);
    near[k].at = now;
    if (name && nameOk(name)) { memset(near[k].name, 0, NAME); strncpy(near[k].name, name, NAME - 1); }
    return -1;
  }

  // Call it once a second or so: forgets what is old, and decides where each thing is.
  void decide(uint32_t now) {
    for (int k = 0; k < nearCount;)
      if (now - near[k].at > NEAR_FOR) near[k] = near[--nearCount]; else k++;
    for (int r = 1; r < MAX_ROOMS; r++)
      if (roomUsed[r] && now - roomHeard[r] > ROOM_GONE) {
        roomUsed[r] = false;
        for (int i = 0; i < MAX_THINGS; i++)
          if (where[i].ever && where[i].room == r) { where[i].room = -1; where[i].since = now; }
      }
    if (sameName && now - sameNameAt > ROOM_GONE) sameName = false;
    for (int i = 0; i < things.count; i++) {
      if (things.t[i].gone) continue;
      Where &w = where[i];
      int best = -1;
      uint32_t latest = 0;
      for (int r = 0; r < MAX_ROOMS; r++) {
        const Sight &s = seen[i][r];
        if (!roomUsed[r] || !s.has || now - s.at > FRESH) continue;
        if (best < 0 || s.rssi8 > seen[i][best].rssi8) best = r;
        if (s.at > latest) latest = s.at;
      }
      if (best < 0) {                                           // nobody hears it right now
        if (w.ever && w.room >= 0 && now - w.lastAny >= AWAY_AFTER) { w.room = -1; w.since = now; }
        continue;
      }
      w.lastAny = latest;
      const bool stillThere = w.ever && w.room >= 0 && roomUsed[w.room] && seen[i][w.room].has && now - seen[i][w.room].at <= FRESH;
      if (stillThere && (best == w.room || seen[i][best].rssi8 < seen[i][w.room].rssi8 + MARGIN * 8)) continue;   // not clearly louder elsewhere: it stays
      if (!w.ever || w.room != best) { w.room = (int8_t)best; w.since = now; }
      w.ever = true;
    }
  }

  // ------------------------------------------------------------ what the boards tell each other
  // One message: this board's room, the whole list of things, and what it hears right now.
  size_t format(char *out, size_t cap, uint32_t now) const {
    size_t n = 0;
    auto add = [&](const char *line) { const size_t l = strlen(line); if (n + l < cap) { memcpy(out + n, line, l); n += l; } };
    char line[80], id[13];
    snprintf(line, sizeof line, "RT1 %s\n", room[0]);
    add(line);
    for (int i = 0; i < things.count; i++) {
      macText(things.t[i].mac, id);
      snprintf(line, sizeof line, "T %s %u %d %s\n", id, things.t[i].version, things.t[i].gone ? 1 : 0, things.t[i].gone ? "-" : things.t[i].name);
      add(line);
      const Sight &s = seen[i][0];
      if (things.t[i].gone || !s.has || now - s.at > FRESH) continue;
      snprintf(line, sizeof line, "S %s %d %lu\n", id, s.rssi8 / 8, (unsigned long)(now - s.at));
      add(line);
    }
    if (n < cap) out[n] = 0;
    return n;
  }

  // Takes in a message from another board. True when the list of things changed, and has to be saved.
  bool parse(const char *in, size_t len, uint32_t now) {
    bool changed = false;
    int from = -1;
    size_t i = 0;
    int lineNo = 0;
    while (i < len && lineNo < 40) {
      char line[80];
      size_t l = 0;
      while (i < len && in[i] != '\n') { if (l < sizeof line - 1) line[l++] = in[i]; i++; }
      i++;
      line[l] = 0;
      if (lineNo++ == 0) {
        if (strncmp(line, "RT1 ", 4) || !nameOk(line + 4)) return false;
        if (!strcmp(line + 4, room[0])) { sameName = true; sameNameAt = now; return false; }
        if ((from = roomOf(line + 4, now)) < 0) return false;
        lastFrom = from;
        continue;
      }
      uint8_t mac[6];
      char id[13];
      if (l < 15 || line[1] != ' ' || line[14] != ' ') continue;
      memcpy(id, line + 2, 12);
      id[12] = 0;
      if (!macFrom(id, mac)) continue;
      char *rest = line + 15, *end = nullptr;
      if (line[0] == 'T') {
        const long version = strtol(rest, &end, 10);
        if (end == rest || *end != ' ' || version < 1 || version > 65535) continue;
        if ((end[1] != '0' && end[1] != '1') || end[2] != ' ') continue;
        Thing o;
        memset(&o, 0, sizeof o);
        memcpy(o.mac, mac, 6);
        o.version = (uint16_t)version;
        o.gone = end[1] == '1';
        if (!o.gone) { if (!nameOk(end + 3)) continue; strncpy(o.name, end + 3, NAME - 1); }
        const bool wasLive = things.find(mac) >= 0 && !things.t[things.find(mac)].gone;
        const int at = things.merge(o);
        if (at >= 0) { changed = true; if (o.gone || !wasLive) clearThing(at); }
      } else if (line[0] == 'S') {
        const long rssi = strtol(rest, &end, 10);
        if (end == rest || *end != ' ' || rssi < -127 || rssi > 20) continue;
        char *end2 = nullptr;
        const long age = strtol(end + 1, &end2, 10);
        if (end2 == end + 1 || *end2 || age < 0 || age > (long)FRESH) continue;
        const int t = things.find(mac);
        if (t < 0 || things.t[t].gone) continue;
        Sight &s = seen[t][from];
        s.has = true;
        s.rssi8 = (int16_t)(rssi * 8);
        s.at = now - (uint32_t)age;
      }
    }
    return changed;
  }
};

}  // namespace rooms
