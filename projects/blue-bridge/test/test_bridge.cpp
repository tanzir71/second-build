// Checks of the rules of Blue Bridge on a computer:  g++ -std=c++17 test_bridge.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/blue_bridge/bridge_logic.h"
#include "../firmware/blue_bridge/mqtt_small.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 11;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace bridge;
typedef std::vector<uint8_t> Bytes;

static Bytes hex(const char *t) {
  Bytes b;
  for (; t[0] && t[1]; t += 2) { unsigned v; sscanf(t, "%2x", &v); b.push_back((uint8_t)v); }
  return b;
}
static Kind rd(const Bytes &b, Reading &r) { return read(b.data(), b.size(), r); }
static Bytes bthome(const char *objects) { Bytes d = hex(objects); Bytes a = {0x02, 0x01, 0x06, (uint8_t)(d.size() + 4), 0x16, 0xD2, 0xFC, 0x40}; a.insert(a.end(), d.begin(), d.end()); return a; }

int main() {
  Reading r;

  // BTHome: the example in its own description, a sensor called "DIY-sensor" at 25.00 degrees and 50.55 percent
  CHECK(rd(hex("0201060B094449592D73656E736F720A16D2FC4002C40903BF13"), r) == BTHOME);
  CHECK(r.has == (TEMP | HUM) && r.temp == 2500 && r.hum == 5055);
  // below zero, a battery, and the other ways to say a temperature
  CHECK(rd(bthome("0164" "0218FC"), r) == BTHOME && r.temp == -1000 && r.batt == 100 && r.has == (TEMP | BATT));
  CHECK(rd(bthome("451101"), r) == BTHOME && r.temp == 2730);
  CHECK(rd(bthome("57EA"), r) == BTHOME && r.temp == -2200);
  CHECK(rd(bthome("5814"), r) == BTHOME && r.temp == 700);
  CHECK(rd(bthome("2E3C" "2F1E"), r) == BTHOME && r.hum == 6000 && r.moist == 3000);
  CHECK(rd(bthome("0C020C"), r) == BTHOME && r.mv == 3074);
  CHECK(rd(bthome("4A1F00"), r) == BTHOME && r.mv == 3100);
  CHECK(rd(bthome("04138A"), r) == NONE);                                        // a pressure with one byte missing: nothing read
  CHECK(rd(bthome("04138A01"), r) == BTHOME && r.press == 100883);
  CHECK(rd(bthome("05138A14"), r) == BTHOME && r.lux == 1346067);
  CHECK(rd(bthome("12E204"), r) == BTHOME && r.co2 == 1250);
  CHECK(rd(bthome("1101"), r) == BTHOME && r.open && rd(bthome("1A00"), r) == BTHOME && !r.open && (r.has & OPEN));
  CHECK(rd(bthome("2D01" "2101"), r) == BTHOME && r.open && r.motion);
  // objects we do not show are stepped over at their right length, and the ones after them are still read
  CHECK(rd(bthome("0009" "3A01" "3C0103" "3E01020304" "5005000000" "F00100" "F101020304" "F2010203" "02C409"), r) == BTHOME && r.has == TEMP && r.temp == 2500);
  CHECK(rd(bthome("5303414243" "5402FFFF" "03BF13"), r) == BTHOME && r.hum == 5055);    // a text and raw data, with their own lengths
  CHECK(rd(bthome("02C409" "30" "03BF13"), r) == BTHOME && r.has == TEMP);              // an object nobody knows: stop there, keep what came before
  CHECK(rd(bthome("02C409" "03BF"), r) == BTHOME && r.has == TEMP);                     // cut short in the middle of a value
  CHECK(rd(bthome("5309414243"), r) == NONE);                                           // a text that says it is longer than the message
  CHECK(rd(bthome("3A01"), r) == NONE);                                                 // only a button: nothing to show
  { Bytes b = bthome("02C409"); b[7] = 0x41; CHECK(rd(b, r) == LOCKED); }               // encryption on
  { Bytes b = bthome("02C409"); b[7] = 0x20; CHECK(rd(b, r) == NONE); b[7] = 0x60; CHECK(rd(b, r) == NONE); }   // version 1 and version 3
  { Bytes b = bthome("02C409"); b[7] = 0x44; CHECK(rd(b, r) == BTHOME && r.temp == 2500); }   // "sends only when something happens" is fine

  // the two thermometer firmwares
  CHECK(rd(hex("0201061016" "1A18" "A4C138123456" "00EA" "37" "5A" "0B86" "2A"), r) == ATC);
  CHECK(r.temp == 2340 && r.hum == 5500 && r.batt == 90 && r.mv == 2950 && r.has == (TEMP | HUM | BATT | VOLT));
  CHECK(rd(hex("1016" "1A18" "A4C138123456" "FFCE" "37" "5A" "0B86" "2A"), r) == ATC && r.temp == -500);
  CHECK(rd(hex("0201061216" "1A18" "56341238C1A4" "2A09" "7C15" "860B" "5A" "07" "04"), r) == PVVX);
  CHECK(r.temp == 2346 && r.hum == 5500 && r.mv == 2950 && r.batt == 90);
  CHECK(rd(hex("1216" "1A18" "56341238C1A4" "18FC" "7C15" "860B" "5A" "07" "04"), r) == PVVX && r.temp == -1000);
  // the same number 0x181A from a thing that is not a thermometer
  CHECK(rd(hex("1216" "1A18" "56341238C1A4" "FF7F" "7C15" "860B" "5A" "07" "04"), r) == NONE);    // 327 degrees
  CHECK(rd(hex("1216" "1A18" "56341238C1A4" "2A09" "FFFF" "860B" "5A" "07" "04"), r) == NONE);    // 655 percent
  CHECK(rd(hex("1216" "1A18" "56341238C1A4" "2A09" "7C15" "0000" "5A" "07" "04"), r) == NONE);    // a battery at 0 volts
  CHECK(rd(hex("0516" "1A18" "2A09"), r) == NONE);
  // not a sensor at all
  CHECK(rd(hex("02010607FF4C0010020B00"), r) == NONE && rd(hex(""), r) == NONE && rd(hex("00"), r) == NONE && rd(hex("FF"), r) == NONE);
  CHECK(rd(hex("0316D2FC"), r) == NONE && rd(hex("0216D2"), r) == NONE && rd(hex("0A16D2FC40"), r) == NONE);

  // noise never breaks the reader, and what it does accept always looks like a reading
  for (int i = 0; i < 300000; i++) {
    uint8_t b[40];
    const size_t n = rnd() % 40;
    for (size_t k = 0; k < n; k++) b[k] = (uint8_t)rnd();
    if (i % 3 == 0 && n > 8) { b[0] = (uint8_t)(n - 1); b[1] = 0x16; b[2] = 0xD2; b[3] = 0xFC; b[4] = 0x40; }
    if (i % 3 == 1 && n > 8) { b[0] = (uint8_t)(n - 1); b[1] = 0x16; b[2] = 0x1A; b[3] = 0x18; }
    const Kind k = read(b, n, r);
    if (k == ATC || k == PVVX) { if (!sane(r.temp, r.hum, r.batt, r.mv)) { CHECK(false); break; } }
    if ((k == NONE || k == LOCKED) && r.has && k != NONE) { CHECK(false); break; }
    if (k == BTHOME && !r.has) { CHECK(false); break; }
  }
  checks++;

  // the table
  {
    Table t;
    uint8_t mac[6] = {1, 2, 3, 4, 5, 0};
    Reading a; a.has = TEMP | HUM; a.temp = 2100; a.hum = 4000;
    CHECK(t.note(mac, PVVX, a, -60, 10) == 0 && t.count == 1 && t.s[0].fresh && t.s[0].count == 1);
    Reading b; b.has = BATT; b.batt = 77;
    CHECK(t.note(mac, PVVX, b, -200, 20) == 0 && t.count == 1);
    CHECK(t.s[0].r.has == (TEMP | HUM | BATT) && t.s[0].r.temp == 2100 && t.s[0].r.batt == 77 && t.s[0].rssi == -127 && t.s[0].heard == 20 && t.s[0].count == 2);
    for (int i = 1; i < MAX_SENSORS; i++) { mac[5] = (uint8_t)i; CHECK(t.note(mac, ATC, a, -70, 100 + i) == i); }
    mac[5] = 99;
    CHECK(t.note(mac, ATC, a, -70, 200) == -1 && t.count == MAX_SENSORS);        // full, and all were heard in the last hour
    CHECK(t.note(mac, ATC, a, -70, 20 + STALE) == 0 && t.s[0].mac[5] == 99 && t.s[0].r.has == (TEMP | HUM));   // the oldest, silent for an hour, gives way
    CHECK(t.find(mac) == 0 && t.forget(mac) && t.count == MAX_SENSORS - 1 && t.find(mac) == -1 && !t.forget(mac));
    CHECK(t.s[0].mac[5] == 1);
  }
  {
    uint8_t mac[6];
    char text[13];
    CHECK(macFrom("A4:C1:38:12:34:56", mac) && mac[0] == 0xA4 && mac[5] == 0x56);
    macText(mac, text);
    CHECK(std::string(text) == "a4c138123456" && macFrom(text, mac) && mac[2] == 0x38);
    for (const char *bad : {"", "a4c13812345", "a4c1381234567", "a4c13812345g", "a4 c1 38 12 34 56"}) CHECK(!macFrom(bad, mac));
    CHECK(!macFrom(nullptr, mac));
    CHECK(nameOk("Bedroom") && nameOk("Baby's room, upstairs") == false && nameOk("Kitchen shelf 2") && nameOk("12345678901234567890") && !nameOk("123456789012345678901"));
    for (const char *bad : {"", "a\"b", "a\\b", "a<b", "a&b", "a\nb"}) CHECK(!nameOk(bad));
  }

  // the list of hidden sensors
  {
    Hidden h;
    uint8_t m[6] = {9, 9, 9, 9, 9, 0};
    CHECK(!h.has(m) && h.sound());
    h.add(m); h.add(m);
    CHECK(h.count == 1 && h.has(m));
    for (int i = 1; i <= MAX_HIDDEN; i++) { m[5] = (uint8_t)i; h.add(m); }
    CHECK(h.count == MAX_HIDDEN && h.has(m) && h.sound());
    m[5] = 0; CHECK(!h.has(m));                                  // the oldest one gave way
    m[5] = 1; CHECK(h.has(m));
    Hidden bad; bad.count = 17; CHECK(!bad.sound());
  }

  // MQTT, byte by byte
  {
    uint8_t out[400];
    size_t n = mqtt::connect(out, sizeof out, "bb", nullptr, nullptr, 60, nullptr, nullptr);
    CHECK(Bytes(out, out + n) == hex("100E" "00044D515454" "04" "02" "003C" "00026262"));
    n = mqtt::connect(out, sizeof out, "bb", "u", "pw", 60, "s", "off");
    CHECK(Bytes(out, out + n) == hex("101D" "00044D515454" "04" "E6" "003C" "00026262" "000173" "00036F6666" "000175" "00027077"));
    n = mqtt::connect(out, sizeof out, "bb", "u", "", 300, nullptr, nullptr);
    CHECK(Bytes(out, out + n) == hex("1011" "00044D515454" "04" "82" "012C" "00026262" "000175"));
    CHECK(mqtt::connect(out, 10, "bb", nullptr, nullptr, 60, nullptr, nullptr) == 0);
    n = mqtt::publish(out, sizeof out, "a/b", "hi", 2, false);
    CHECK(Bytes(out, out + n) == hex("3007" "0003612F62" "6869"));
    n = mqtt::publish(out, sizeof out, "a/b", "", 0, true);
    CHECK(Bytes(out, out + n) == hex("3105" "0003612F62"));
    CHECK(mqtt::publish(out, sizeof out, "a/#", "x", 1, false) == 0 && mqtt::publish(out, sizeof out, "+/b", "x", 1, false) == 0 && mqtt::publish(out, sizeof out, "", "x", 1, false) == 0);
    CHECK(mqtt::publish(out, 8, "a/b", "hi", 2, false) == 0);
    std::string big(200, 'x');                                 // long enough for a length field of two bytes
    n = mqtt::publish(out, sizeof out, "t", big.c_str(), big.size(), false);
    CHECK(n == 1 + 2 + 3 + 200 && out[1] == 0xCB && out[2] == 0x01 && out[3] == 0 && out[4] == 1 && out[5] == 't' && out[6] == 'x');
    uint8_t len[4];
    CHECK(mqtt::lengthField(len, 0) == 1 && len[0] == 0);
    CHECK(mqtt::lengthField(len, 127) == 1 && len[0] == 0x7F);
    CHECK(mqtt::lengthField(len, 128) == 2 && len[0] == 0x80 && len[1] == 0x01);
    CHECK(mqtt::lengthField(len, 16383) == 2 && len[0] == 0xFF && len[1] == 0x7F);
    CHECK(mqtt::lengthField(len, 16384) == 3 && len[0] == 0x80 && len[1] == 0x80 && len[2] == 0x01);
    CHECK(mqtt::ping(out) == 2 && out[0] == 0xC0 && out[1] == 0);
    CHECK(mqtt::connack(hex("20020000").data(), 4) == 0 && mqtt::connack(hex("20020005").data(), 4) == 5 && mqtt::connack(hex("20020004").data(), 4) == 4);
    CHECK(mqtt::connack(hex("200200").data(), 3) == -1 && mqtt::connack(hex("30020000").data(), 4) == -1 && mqtt::connack(hex("20020009").data(), 4) == -1);
  }

  if (failed) { printf("bridge: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("bridge: all %d checks passed\n", checks);
  return 0;
}
