// Checks of the rules of Room Tell on a computer:  g++ -std=c++17 test_room.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include <string>
#include "../firmware/room_tell/room_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 5;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace rooms;

static const uint8_t KEYS[6] = {0xC3, 0x11, 0x22, 0x33, 0x44, 0x55}, BAG[6] = {0xF0, 1, 2, 3, 4, 5}, BAND[6] = {0x10, 9, 8, 7, 6, 5};
static const char *roomName(const House &h, int thing) { return !h.where[thing].ever ? "?" : h.where[thing].room < 0 ? "away" : h.room[h.where[thing].room]; }
// one board tells another what it knows
static bool tell(const House &from, House &to, uint32_t now) { char m[900]; const size_t n = from.format(m, sizeof m, now); return to.parse(m, n, now); }

int main() {
  // names and addresses
  CHECK(nameOk("Keys") && nameOk("Living room") && nameOk("123456789012345") && !nameOk("1234567890123456") && !nameOk("") && !nameOk(nullptr));
  for (const char *bad : {" Keys", "Keys ", "a\"b", "a\\b", "a<b", "a&b", "a\nb", "caf\xC3\xA9"}) CHECK(!nameOk(bad));
  uint8_t mac[6];
  char id[13];
  CHECK(macFrom("C3:11:22:33:44:55", mac) && !memcmp(mac, KEYS, 6));
  macText(mac, id);
  CHECK(std::string(id) == "c31122334455" && !macFrom("c3112233445", mac) && !macFrom("c311223344556", mac) && !macFrom("zz1122334455", mac));
  {
    char h[40];
    hostFor("Room", false, h, sizeof h); CHECK(std::string(h) == "roomtell");
    hostFor("Kitchen", true, h, sizeof h); CHECK(std::string(h) == "roomtell-kitchen");
    hostFor("Living room 2", true, h, sizeof h); CHECK(std::string(h) == "roomtell-living-room-2");
    hostFor("Mum's  room!", true, h, sizeof h); CHECK(std::string(h) == "roomtell-mum-s-room");
    hostFor("!!!", true, h, sizeof h); CHECK(std::string(h) == "roomtell");
    char tiny[12];
    hostFor("Kitchen", true, tiny, sizeof tiny); CHECK(strlen(tiny) < sizeof tiny && std::string(tiny).rfind("roomtell", 0) == 0);
  }
  // which addresses can be followed
  CHECK(stable(BAND, false));                                    // a public address
  CHECK(stable(KEYS, true) && stable(BAG, true));                // random, first two bits 11: fixed
  { const uint8_t phone[6] = {0x5A, 1, 2, 3, 4, 5}, other[6] = {0x2A, 1, 2, 3, 4, 5}, odd[6] = {0x9A, 1, 2, 3, 4, 5}; CHECK(!stable(phone, true) && !stable(other, true) && !stable(odd, true)); }

  // the list of things on one board
  {
    Things t;
    CHECK(t.put(KEYS, "Keys") == 0 && t.put(BAG, "Bag") == 1 && t.count == 2 && t.live() == 2 && t.t[0].version == 1);
    CHECK(t.put(KEYS, "House keys") == 0 && t.t[0].version == 2 && std::string(t.t[0].name) == "House keys" && t.count == 2);
    CHECK(t.put(BAND, "bad\"name") == -1 && t.count == 2);
    CHECK(t.forget(BAG) && t.t[1].gone && t.t[1].version == 2 && t.live() == 1 && !t.forget(BAG) && !t.forget(BAND));
    CHECK(t.put(BAG, "Bag again") == 1 && !t.t[1].gone && t.t[1].version == 3);
    CHECK(t.sound());
    { Things top = t; top.t[0].version = 65535; CHECK(top.put(KEYS, "Again") == -1 && !top.forget(KEYS) && top.t[0].version == 65535); }   // the count of changes never wraps round to zero
    for (int i = 0; i < 6; i++) { uint8_t m[6] = {0xC0, 0, 0, 0, 0, (uint8_t)i}; CHECK(t.put(m, "Thing") == 2 + i); }
    CHECK(t.count == MAX_THINGS && t.put(BAND, "Band") == -1);   // full
    CHECK(t.forget(KEYS) && t.put(BAND, "Band") == 0 && !memcmp(t.t[0].mac, BAND, 6) && t.t[0].version == 1);   // a forgotten thing's place is used again
    Things bad = t; bad.count = 9; CHECK(!bad.sound());
    bad = t; memcpy(bad.t[3].mac, bad.t[2].mac, 6); CHECK(!bad.sound());
    bad = t; memset(bad.t[2].name, 'x', NAME); CHECK(!bad.sound());
  }

  // two boards agree on the list, whoever hears whom first
  {
    House a, b;
    a.setRoom("Kitchen"); b.setRoom("Bedroom");
    a.put(KEYS, "Keys");
    CHECK(tell(a, b, 10) && b.things.count == 1 && std::string(b.things.t[0].name) == "Keys" && !tell(a, b, 11));   // the second time nothing is new
    b.put(KEYS, "House keys");                                   // renamed on the other board
    CHECK(!tell(a, b, 12) && tell(b, a, 12) && std::string(a.things.t[0].name) == "House keys" && a.things.t[0].version == 2);
    b.put(BAG, "Bag");
    a.forget(KEYS);
    CHECK(tell(a, b, 13) && tell(b, a, 13));
    CHECK(a.things.live() == 1 && b.things.live() == 1 && a.things.t[a.things.find(BAG)].gone == false && b.things.t[b.things.find(KEYS)].gone);
    House c;                                                     // a board that joins later learns the live thing, and not the forgotten one
    c.setRoom("Hall");
    CHECK(tell(a, c, 14) && c.things.count == 1 && !memcmp(c.things.t[0].mac, BAG, 6));
    CHECK(a.roomOf("Bedroom", 14) > 0 && b.roomOf("Kitchen", 14) > 0);
  }

  // one board: here, then away
  {
    House h;
    h.setRoom("Home");
    const int k = h.put(KEYS, "Keys");
    h.decide(5);
    CHECK(std::string(roomName(h, k)) == "?");                   // never heard yet
    CHECK(h.heard(KEYS, -60, true, nullptr, 10) == k);
    h.decide(10);
    CHECK(std::string(roomName(h, k)) == "Home" && h.where[k].since == 10);
    for (uint32_t t = 11; t < 10 + AWAY_AFTER; t++) { h.decide(t); if (std::string(roomName(h, k)) != "Home") { CHECK(false); break; } }
    h.decide(10 + AWAY_AFTER);
    CHECK(std::string(roomName(h, k)) == "away" && h.where[k].since == 10 + AWAY_AFTER);
    h.heard(KEYS, -80, true, nullptr, 500);
    h.decide(500);
    CHECK(std::string(roomName(h, k)) == "Home" && h.where[k].since == 500);
  }

  // three boards: the loudest room wins, a little louder is not enough, and a silent room loses
  {
    House kitchen, bedroom, hall;
    kitchen.setRoom("Kitchen"); bedroom.setRoom("Bedroom"); hall.setRoom("Hall");
    const int k = kitchen.put(KEYS, "Keys");
    tell(kitchen, bedroom, 1); tell(kitchen, hall, 1);
    House *all[3] = {&kitchen, &bedroom, &hall};
    auto round = [&](uint32_t now, int rk, int rb, int rh) {     // what each room hears (0: nothing), then everybody tells everybody
      const int r[3] = {rk, rb, rh};
      for (int i = 0; i < 3; i++) if (r[i]) for (int n = 0; n < 4; n++) all[i]->heard(KEYS, r[i], true, nullptr, now);
      for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if (i != j) tell(*all[i], *all[j], now);
      for (int i = 0; i < 3; i++) all[i]->decide(now);
    };
    auto agree = [&](const char *want) { bool ok = true; for (int i = 0; i < 3; i++) ok &= std::string(roomName(*all[i], all[i]->things.find(KEYS))) == want; return ok; };
    (void)k;
    round(10, -55, -75, -80);
    CHECK(agree("Kitchen"));
    for (uint32_t t = 13; t < 60; t += 3) round(t, -70, -66, -85);         // the bedroom is 4 louder: not enough
    CHECK(agree("Kitchen"));
    for (uint32_t t = 60; t < 120; t += 3) round(t, -75, -60, -85);        // 15 louder: it has moved
    CHECK(agree("Bedroom"));
    for (uint32_t t = 120; t < 180; t += 3) round(t, -64, -60, -85);       // back to a close call: it stays where it is
    CHECK(agree("Bedroom"));
    for (uint32_t t = 180; t < 180 + FRESH + 9; t += 3) round(t, -85, 0, -88);   // the bedroom stops hearing it
    CHECK(agree("Kitchen"));
    for (uint32_t t = 240; t < 240 + FRESH + AWAY_AFTER + 9; t += 3) round(t, 0, 0, 0);
    CHECK(agree("away"));
    round(700, 0, 0, -50);
    CHECK(agree("Hall"));
    // the bedroom board loses power: the others drop the room, and a thing last seen there goes away in time
    for (uint32_t t = 703; t < 760; t += 3) round(t, -80, -50, -82);
    CHECK(agree("Bedroom"));
    for (uint32_t t = 760; t < 760 + ROOM_GONE + AWAY_AFTER + FRESH + 9; t += 3) {
      for (int i : {0, 2}) for (int j : {0, 2}) if (i != j) tell(*all[i], *all[j], t);
      kitchen.decide(t); hall.decide(t);
    }
    CHECK(std::string(roomName(kitchen, kitchen.things.find(KEYS))) == "away" && kitchen.roomOf("Hall", 2000) > 0);
    CHECK(kitchen.lastFrom == kitchen.roomOf("Hall", 2000));
    int used = 0;
    for (int r = 1; r < MAX_ROOMS; r++) used += kitchen.roomUsed[r];
    CHECK(used == 1);                                            // only the hall is left
  }

  // two boards with the same room name are told so, and do not confuse each other
  {
    House a, b;
    a.setRoom("Room"); b.setRoom("Room");
    a.put(KEYS, "Keys");
    CHECK(!tell(a, b, 5) && b.sameName && b.things.count == 0);
    b.decide(5 + ROOM_GONE + 1);
    CHECK(!b.sameName);
  }

  // strangers near the board
  {
    House h;
    h.put(KEYS, "Keys");
    const uint8_t phone[6] = {0x5A, 1, 2, 3, 4, 5};
    CHECK(h.heard(phone, -40, true, nullptr, 10) == -1 && h.nearCount == 1 && !h.near[0].fixed);
    CHECK(h.heard(BAND, -50, false, "Mi Band", 11) == -1 && h.nearCount == 2 && h.near[1].fixed && std::string(h.near[1].name) == "Mi Band");
    CHECK(h.heard(BAND, -48, false, "bad\"name", 12) == -1 && h.nearCount == 2 && std::string(h.near[1].name) == "Mi Band" && h.near[1].rssi == -48);
    for (int i = 0; i < 6; i++) { const uint8_t m[6] = {0x40, 0, 0, 0, 0, (uint8_t)i}; h.heard(m, -90 + i, true, nullptr, 13); }
    CHECK(h.nearCount == MAX_NEAR);
    const uint8_t weak[6] = {0x41, 0, 0, 0, 0, 1}, strong[6] = {0x41, 0, 0, 0, 0, 2};
    h.heard(weak, -99, true, nullptr, 14);
    CHECK(h.nearCount == MAX_NEAR);
    bool in = false;
    for (int i = 0; i < h.nearCount; i++) in |= !memcmp(h.near[i].mac, weak, 6);
    CHECK(!in);                                                  // full of louder ones: the weak newcomer is left out
    h.heard(strong, -30, true, nullptr, 14);
    in = false;
    for (int i = 0; i < h.nearCount; i++) in |= !memcmp(h.near[i].mac, strong, 6);
    CHECK(in);
    CHECK(h.put(BAND, "Band") == 1);                             // made one of ours: it leaves the strangers
    in = false;
    for (int i = 0; i < h.nearCount; i++) in |= !memcmp(h.near[i].mac, BAND, 6);
    CHECK(!in && h.nearCount == MAX_NEAR - 1);
    h.decide(14 + NEAR_FOR + 1);
    CHECK(h.nearCount == 0);
  }

  // messages that are damaged, or not from one of our boards
  {
    House h;
    h.setRoom("Kitchen");
    h.put(KEYS, "Keys");
    auto say = [&](const char *m) { return h.parse(m, strlen(m), 100); };
    CHECK(!say("") && !say("hello") && !say("RT2 Bedroom\n") && !say("RT1 \n") && !say("RT1 bad\"name\nT c31122334455 9 0 X\n"));
    CHECK(std::string(h.things.t[0].name) == "Keys");
    CHECK(say("RT1 Bedroom\nT c31122334455 5 0 Car keys\n") && std::string(h.things.t[0].name) == "Car keys");
    CHECK(!say("RT1 Bedroom\nT c31122334455 5 0 Older\nT c31122334455 0 0 Zero\nT c31122334455 70000 0 Big\nT c31122334455 6 2 Flag\nT c31122334455 6 0 bad<name\nT c3112233445 6 0 Short\nT c31122334455 x 0 Text\nT c311223344556 0 X\n"));
    CHECK(std::string(h.things.t[0].name) == "Car keys" && h.things.t[0].version == 5);
    say("RT1 Bedroom\nS c31122334455 -50 3\nS c31122334455 -500 3\nS c31122334455 -40 999\nS c31122334455 -40\nS f00102030405 -40 1\nS c31122334455 -40 1x\n");
    const int r = h.roomOf("Bedroom", 100);
    CHECK(h.seen[0][r].has && h.seen[0][r].rssi8 == -400 && h.seen[0][r].at == 97);
    // a list too long for the board is taken as far as it fits
    std::string big = "RT1 Hall\n";
    for (int i = 0; i < 30; i++) { char l[60]; snprintf(l, sizeof l, "T c000000000%02x 1 0 Thing %d\n", i, i); big += l; }
    CHECK(h.parse(big.c_str(), big.size(), 100) && h.things.count == MAX_THINGS && h.things.sound());
    // noise
    for (int i = 0; i < 200000; i++) {
      char m[200];
      const size_t n = rnd() % 200;
      static const char pool[] = "RT1 STcf0123456789 -\n\n  Kitchen";
      for (size_t k = 0; k < n; k++) m[k] = i % 2 ? (char)rnd() : pool[rnd() % (sizeof pool - 1)];
      if (i % 4 == 0 && n > 12) memcpy(m, "RT1 Bedroom\n", 12);
      h.parse(m, n, 100 + i);
      if (!h.things.sound()) { CHECK(false); break; }
    }
    checks++;
    // what a board sends, another board reads back the same
    House a, b;
    a.setRoom("Living room"); b.setRoom("Study");
    for (int i = 0; i < MAX_THINGS; i++) { const uint8_t m[6] = {0xC0, 1, 2, 3, 4, (uint8_t)i}; a.put(m, "123456789012345"); a.heard(m, -127 + i, true, nullptr, 50); }
    char m[900];
    const size_t n = a.format(m, sizeof m, 52);
    CHECK(n > 0 && n < 700 && b.parse(m, n, 52) && b.things.count == MAX_THINGS);
    const int ra = b.roomOf("Living room", 52);
    bool same = true;
    for (int i = 0; i < MAX_THINGS; i++) same &= !strcmp(b.things.t[i].name, "123456789012345") && b.seen[i][ra].has && b.seen[i][ra].rssi8 == (-127 + i) * 8 && b.seen[i][ra].at == 50;
    CHECK(same);
    char tiny[40];
    CHECK(a.format(tiny, sizeof tiny, 52) < sizeof tiny);        // a buffer that is too small is never overrun
  }

  if (failed) { printf("room: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("room: all %d checks passed\n", checks);
  return 0;
}
