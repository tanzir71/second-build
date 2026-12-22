// Checks on a computer how Tag Scan tells trackers from everything else, and how it counts their minutes.
//   g++ -std=c++17 test_tags.cpp -o test_tags && ./test_tags
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../firmware/tag_scan/tag_logic.h"

using namespace tags;
typedef std::vector<uint8_t> Bytes;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// One part of a message: length, type, data.
static Bytes part(uint8_t type, Bytes data) {
  Bytes p = {(uint8_t)(data.size() + 1), type};
  p.insert(p.end(), data.begin(), data.end());
  return p;
}
static Bytes operator+(Bytes a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); return a; }
static Bytes fill(Bytes start, size_t to) { while (start.size() < to) start.push_back((uint8_t)(start.size() * 37 + 11)); return start; }
static Kind kindOf(const Bytes &b) { return classify(b.data(), b.size()); }
static const Bytes FLAGS = part(0x01, {0x06});

int main() {
  // Apple's Find My message: maker 4C 00, type 12, length 19, a status byte, then 24 bytes of key
  const Bytes airtag = part(0xFF, fill({0x4C, 0x00, 0x12, 0x19, 0x10}, 29));
  CHECK(airtag.size() == 31 && kindOf(airtag) == AIRTAG);
  CHECK(kindOf(part(0xFF, fill({0x4C, 0x00, 0x12, 0x19, 0x14}, 29))) == AIRTAG);        // other bits of the status do not matter
  CHECK(kindOf(part(0xFF, fill({0x4C, 0x00, 0x12, 0x19, 0x00}, 29))) == APPLE_OTHER);   // a phone or laptop
  CHECK(kindOf(part(0xFF, fill({0x4C, 0x00, 0x12, 0x19, 0x18}, 29))) == APPLE_OTHER);   // earphones
  CHECK(kindOf(FLAGS + airtag) == NONE || kindOf(FLAGS + airtag) == AIRTAG);            // 34 bytes is longer than a real message, but must not crash
  // Apple things that are not trackers away from their owner
  CHECK(kindOf(part(0xFF, {0x4C, 0x00, 0x12, 0x02, 0x10, 0x03})) == NONE);              // a tag near its owner
  CHECK(kindOf(FLAGS + part(0xFF, fill({0x4C, 0x00, 0x02, 0x15}, 25))) == NONE);        // an iBeacon
  CHECK(kindOf(FLAGS + part(0xFF, {0x4C, 0x00, 0x10, 0x05, 0x01, 0x18, 0x2A, 0x3B, 0x4C})) == NONE);   // a phone saying it is near
  CHECK(kindOf(part(0xFF, {0x4C, 0x00, 0x07, 0x19, 0x01, 0x02, 0x20})) == NONE);        // earphones offering to pair
  CHECK(kindOf(part(0xFF, fill({0x4D, 0x00, 0x12, 0x19, 0x10}, 29))) == NONE);          // another maker
  CHECK(kindOf(part(0xFF, {0x4C, 0x00, 0x12, 0x19})) == NONE);                          // cut off before the status

  CHECK(kindOf(FLAGS + part(0x03, {0xED, 0xFE}) + part(0x16, {0xED, 0xFE, 0x02, 0x00, 0xA1, 0xB2, 0xC3, 0xD4})) == TILE);
  CHECK(kindOf(part(0x16, {0xED, 0xFE, 0x01, 0x00, 0xA1})) == NONE);
  CHECK(kindOf(FLAGS + part(0x03, {0x5A, 0xFD}) + part(0x16, fill({0x5A, 0xFD, 0x13}, 22))) == SAMSUNG);
  CHECK(kindOf(part(0x16, fill({0x5A, 0xFD, 0x17}, 22))) == SAMSUNG);
  CHECK(kindOf(part(0x16, fill({0x5A, 0xFD, 0x21}, 22))) == NONE);
  CHECK(kindOf(FLAGS + part(0x16, fill({0xAA, 0xFE, 0x40}, 23))) == GOOGLE);
  CHECK(kindOf(FLAGS + part(0x16, fill({0xAA, 0xFE, 0x41}, 23))) == GOOGLE);
  CHECK(kindOf(FLAGS + part(0x03, {0xAA, 0xFE}) + part(0x16, {0xAA, 0xFE, 0x10, 0xEE, 0x03, 'a', 'b', 'c'})) == NONE);   // a beacon that sends a web address
  CHECK(kindOf(FLAGS + part(0x16, fill({0xAA, 0xFE, 0x00}, 20))) == NONE);              // a beacon that sends a number
  CHECK(kindOf(FLAGS + part(0x03, {0x33, 0xFE})) == CHIPOLO);
  CHECK(kindOf(FLAGS + part(0x02, {0x0F, 0x18, 0x33, 0xFE})) == CHIPOLO);               // second in a list
  CHECK(kindOf(part(0x16, {0x33, 0xFE, 0x01, 0x02})) == CHIPOLO);
  CHECK(kindOf(FLAGS + part(0x03, {0x25, 0xFA})) == PEBBLEBEE);
  // ordinary things: a heart-rate band, a keyboard, a name only, nothing at all
  CHECK(kindOf(FLAGS + part(0x03, {0x0D, 0x18}) + part(0x09, {'B', 'a', 'n', 'd'})) == NONE);
  CHECK(kindOf(FLAGS + part(0x03, {0x12, 0x18}) + part(0x19, {0xC1, 0x03})) == NONE);
  CHECK(kindOf(part(0x09, {'T', 'i', 'l', 'e'})) == NONE);
  CHECK(kindOf({}) == NONE && classify(nullptr, 0) == NONE);

  // broken messages: a part that says it is longer than the message, a zero length, one byte only
  CHECK(kindOf({0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10}) == NONE);
  CHECK(kindOf({0x00, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10}) == NONE);
  CHECK(kindOf({0x05}) == NONE && kindOf({0x01}) == NONE && kindOf({0x01, 0xFF}) == NONE);
  CHECK(kindOf({0x02, 0x16, 0xED}) == NONE && kindOf({0x03, 0x16, 0xED, 0xFE}) == NONE);
  CHECK(kindOf({0x02, 0x03, 0x33}) == NONE);                                           // half a service number
  // nothing past the end is ever read: a perfect tracker sits right behind the message, and is not found
  {
    Bytes b = FLAGS + airtag;
    CHECK(classify(b.data(), FLAGS.size()) == NONE);
    CHECK(classify(b.data(), FLAGS.size() + 6) == NONE);
    for (size_t n = 0; n < b.size(); n++) CHECK(classify(b.data(), n) == NONE);
    CHECK(classify(b.data(), b.size()) == AIRTAG);
  }
  // 200,000 messages of random bytes: it answers something sensible and never runs off the end
  srand(7);
  for (int i = 0; i < 200000; i++) {
    const size_t n = (size_t)(rand() % 63);
    uint8_t *b = new uint8_t[n ? n : 1];
    for (size_t k = 0; k < n; k++) b[k] = (uint8_t)rand();
    const Kind k = classify(b, n);
    if (k >= KINDS) { CHECK(false); }
    delete[] b;
  }
  checks++;

  const uint8_t A[6] = {1, 2, 3, 4, 5, 6}, B[6] = {9, 9, 9, 9, 9, 9};
  {  // minutes are counted once each, however often the tracker is heard in them
    Table t;
    for (uint32_t s = 1000; s < 1000 + 29 * 60; s += 2) t.see(A, AIRTAG, -60, s);
    CHECK(t.count == 1 && t.tag[0].minutes >= 29 && t.tag[0].minutes <= 30);
    Table u;
    for (uint32_t s = 600; s < 600 + 20 * 60; s += 2) u.see(A, AIRTAG, -60, s);
    CHECK(u.tag[0].minutes == 20 && !u.flagged(u.tag[0], 600 + 20 * 60));
    for (uint32_t s = 600 + 20 * 60; s < 600 + 30 * 60; s += 2) u.see(A, AIRTAG, -60, s);
    CHECK(u.tag[0].minutes == 30 && u.flagged(u.tag[0], 600 + 30 * 60) && u.flaggedCount(600 + 30 * 60) == 1);
    // two minutes after the last message it is no longer near, so no longer flagged
    CHECK(u.near(u.tag[0], 600 + 30 * 60 + 100) && !u.near(u.tag[0], 600 + 30 * 60 + 130) && u.flaggedCount(600 + 30 * 60 + 130) == 0);
    // it comes back an hour later: the minutes it had still count
    u.see(A, AIRTAG, -70, 600 + 90 * 60);
    CHECK(u.tag[0].minutes == 31 && u.flagged(u.tag[0], 600 + 90 * 60 + 5));
  }
  {  // a tracker heard only now and then is not flagged in half an hour
    Table t;
    for (uint32_t s = 0; s < 30 * 60; s += 300) t.see(A, TILE, -80, s);
    CHECK(t.tag[0].minutes == 6 && !t.flagged(t.tag[0], 30 * 60));
  }
  {  // signal: the last one and the strongest. Two trackers are two rows. A changed kind is kept
    Table t;
    t.see(A, SAMSUNG, -80, 10); t.see(A, SAMSUNG, -52, 11); t.see(A, SAMSUNG, -70, 12); t.see(B, TILE, -90, 12);
    CHECK(t.count == 2 && t.tag[0].rssi == -70 && t.tag[0].best == -52 && t.tag[0].first == 10 && t.tag[0].last == 12);
    CHECK(t.nearCount(60) == 2 && t.nearCount(131) == 2 && t.nearCount(132) == 0);
    t.see(B, TILE, -90, 100);
    CHECK(t.nearCount(133) == 1 && t.nearCount(220) == 0);
    t.see(A, NONE, -40, 13); t.see(A, KINDS, -40, 13);
    CHECK(t.tag[0].rssi == -70 && t.tag[0].kind == SAMSUNG);
    t.clear();
    CHECK(t.count == 0 && t.nearCount(60) == 0);
  }
  {  // gone for six hours: dropped. The others stay, in order
    Table t;
    t.see(A, AIRTAG, -60, 100); t.see(B, TILE, -60, 5000);
    t.tidy(100 + 6 * 3600 - 1);
    CHECK(t.count == 2);
    t.tidy(100 + 6 * 3600);
    CHECK(t.count == 1 && t.tag[0].kind == TILE);
  }
  {  // a full list: the one heard longest ago makes room, and its minutes do not pass to the newcomer
    Table t;
    for (int i = 0; i < MAX_TAGS; i++) { const uint8_t m[6] = {(uint8_t)i, 0, 0, 0, 0, 1}; for (uint32_t s = 0; s < 300; s += 60) t.see(m, GOOGLE, -60, 1000 + (uint32_t)i + s); }
    CHECK(t.count == MAX_TAGS && t.tag[0].minutes >= 5);
    const uint8_t fresh[6] = {0xEE, 0, 0, 0, 0, 1}, first[6] = {0, 0, 0, 0, 0, 1};
    t.see(first, GOOGLE, -60, 2000);                       // number 0 was heard again, so number 1 is now the oldest
    t.see(fresh, CHIPOLO, -40, 2001);
    CHECK(t.count == MAX_TAGS && t.tag[1].mac[0] == 0xEE && t.tag[1].minutes == 1 && t.tag[1].kind == CHIPOLO && t.tag[1].first == 2001);
    CHECK(t.tag[0].mac[0] == 0 && t.tag[0].last == 2000);
  }
  {  // the clock of the board runs over after 136 years. Nothing breaks
    Table t;
    const uint32_t start = 0xFFFFFFFFu - 600;
    for (uint32_t i = 0; i < 40 * 60; i += 5) t.see(A, AIRTAG, -60, start + i);
    CHECK(t.count == 1 && t.tag[0].minutes >= 39 && t.flagged(t.tag[0], start + 40 * 60));
    t.tidy(start + 40 * 60);
    CHECK(t.count == 1);
  }
  if (failed) { printf("tags: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("tags: all %d checks passed\n", checks);
  return 0;
}
