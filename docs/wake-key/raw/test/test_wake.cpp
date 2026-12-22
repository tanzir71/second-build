// Checks the wake-up message and the list of Wake Key on a computer.
//   g++ -std=c++17 test_wake.cpp -o test_wake && ./test_wake
#include <cstdio>
#include <string>

#include "../firmware/wake_key/wake_logic.h"

using namespace wake;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

int main() {
  uint8_t mac[6];
  const uint8_t want[6] = {0x3c, 0x52, 0x82, 0x4a, 0x10, 0x9f};
  // the ways people write an address
  for (const char *text : {"3C:52:82:4A:10:9F", "3c:52:82:4a:10:9f", "3C-52-82-4A-10-9F", "3c52.824a.109f", "3c52824a109f", " 3C 52 82 4A 10 9F "}) {
    memset(mac, 0, 6);
    CHECK(parseMac(text, mac));
    CHECK(!memcmp(mac, want, 6));
  }
  // and the ways it goes wrong
  for (const char *text : {"", "3C:52:82:4A:10", "3C:52:82:4A:10:9F:00", "3C:52:82:4A:10:9G", "00:00:00:00:00:00", "FF:FF:FF:FF:FF:FF", "ff-ff-ff-ff-ff-ff", "hello", "3C:52:82:4A:10:9", "192.168.1.20"}) {
    uint8_t keep[6] = {1, 2, 3, 4, 5, 6};
    CHECK(!parseMac(text, keep));
    CHECK(keep[0] == 1 && keep[5] == 6);          // a refused address changes nothing
  }
  char text[18];
  macText(want, text);
  CHECK(std::string(text) == "3C:52:82:4A:10:9F");

  {  // the message itself: 6 bytes of FF, then the address 16 times
    uint8_t p[PACKET];
    magicPacket(want, p);
    CHECK(PACKET == 102);
    for (int i = 0; i < 6; i++) CHECK(p[i] == 0xff);
    for (int n = 0; n < 16; n++) CHECK(!memcmp(p + 6 + n * 6, want, 6));
    // the example every guide uses: 01:02:03:04:05:06
    const uint8_t simple[6] = {1, 2, 3, 4, 5, 6};
    magicPacket(simple, p);
    CHECK(p[6] == 1 && p[11] == 6 && p[12] == 1 && p[96] == 1 && p[101] == 6);
  }
  // who is "everybody" on a network. Addresses as the board holds them: the first number in the lowest byte
  const auto ip = [](uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return a | b << 8 | c << 16 | d << 24; };
  CHECK(broadcastOf(ip(192, 168, 1, 20), ip(255, 255, 255, 0)) == ip(192, 168, 1, 255));
  CHECK(broadcastOf(ip(10, 0, 5, 7), ip(255, 0, 0, 0)) == ip(10, 255, 255, 255));
  CHECK(broadcastOf(ip(192, 168, 0, 130), ip(255, 255, 255, 128)) == ip(192, 168, 0, 255));
  CHECK(broadcastOf(ip(172, 16, 4, 9), ip(255, 255, 252, 0)) == ip(172, 16, 7, 255));

  CHECK(nameOk("Desk PC") && nameOk("\xe0\xa6\x95\xe0\xa6\xae\xe0\xa7\x8d\xe0\xa6\xaa\xe0\xa6\xbf\xe0\xa6\x89\xe0\xa6\x9f\xe0\xa6\xbe\xe0\xa6\xb0"));
  CHECK(!nameOk("") && !nameOk("a\"b") && !nameOk("a\\b") && !nameOk("a\nb") && !nameOk(std::string(MAX_NAME + 1, 'x').c_str()));

  {  // the list: add, save, read back, remove
    List l;
    CHECK(l.add("Desk PC", "3C:52:82:4A:10:9F"));
    CHECK(l.add("NAS", "001132aabbcc"));
    CHECK(!l.add("Bad", "not an address"));
    CHECK(!l.add("", "3C:52:82:4A:10:9F"));
    CHECK(l.count == 2);
    char saved[512];
    CHECK(l.write(saved, sizeof saved) == strlen(saved));
    CHECK(std::string(saved) == "Desk PC\t3C:52:82:4A:10:9F\nNAS\t00:11:32:AA:BB:CC\n");
    List back;
    back.read(saved);
    CHECK(back.count == 2 && !strcmp(back.pc[1].name, "NAS") && !memcmp(back.pc[0].mac, want, 6));
    back.read("rubbish\nOk\t01:02:03:04:05:06\n\t01:02:03:04:05:06\nBad\tzz\nLast\t0a0b0c0d0e0f");
    CHECK(back.count == 2 && !strcmp(back.pc[0].name, "Ok") && back.pc[1].mac[5] == 0x0f);
    back.read("");
    CHECK(back.count == 0);
    CHECK(!l.remove(5) && !l.remove(-1) && l.remove(0) && l.count == 1 && !strcmp(l.pc[0].name, "NAS"));
    for (int i = 0; i < MAX_PCS + 3; i++) l.add("More", "01:02:03:04:05:06");
    CHECK(l.count == MAX_PCS);
    char small[30];
    CHECK(l.write(small, sizeof small) == strlen(small) && strlen(small) < sizeof small);
  }
  if (failed) { printf("wake: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("wake: all %d checks passed\n", checks);
  return 0;
}
