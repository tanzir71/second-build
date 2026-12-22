// The rules of Call Bell, with no Arduino in them, so a computer can test them.
// Tested in ../../test/test_bell.cpp
//
// Two boards talk with short radio messages that any board in range can hear. Radio loses
// messages, so a ring is sent again until the other side answers, and the other side makes
// sure that a ring it hears five times still sounds only once.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace bell {

const uint32_t RETRY_MS = 200;      // send the ring again this often...
const int TRIES = 5;                // ...this many times in all, then give up
const uint32_t HELLO_MS = 10000;    // say "I am here" this often
const uint32_t QUIET_MS = 35000;    // three hellos missed: the other side is silent
const uint32_t RING_MS = 1800;      // the bell: three beeps
const uint32_t SAME_RING_MS = 3000; // the same ring heard again inside this time does not ring again
const uint32_t SHOW_OK_MS = 1500;   // light on: the other side has heard it
const uint32_t SHOW_FAIL_MS = 3000; // light flickers: nobody answered

enum Type : uint8_t { RING = 1, ANSWER = 2, HELLO = 3 };

#pragma pack(push, 1)
struct Packet {
  char magic[3];    // "CB1"
  uint8_t type;
  uint16_t house;   // both boards have the same house number
  uint16_t ring;    // which ring this is
  uint32_t from;    // who sends it
  uint32_t to;      // for an answer: whose ring it answers
};
#pragma pack(pop)

class Bell {
 public:
  Bell(uint16_t house, uint32_t me, uint16_t firstRing = 0) : house(house), me(me), ring(firstRing) {}

  // ---- what happens ----
  void press(uint32_t ms) {                      // the button went down
    if (state == WAITING) return;                // one ring at a time
    ring++;
    state = WAITING;
    tries = 1;
    sentAt = ms;
    push(RING, ring, 0);
  }

  void receive(const uint8_t *data, size_t n, uint32_t ms) {
    Packet p;
    if (n != sizeof p) return;
    memcpy(&p, data, sizeof p);
    if (memcmp(p.magic, "CB1", 3) != 0 || p.house != house || p.from == me) return;
    heard = true;
    heardAt = ms;
    if (p.type == RING) {
      push(ANSWER, p.ring, p.from);              // always answer: our first answer may have been lost
      const bool again = rang && p.from == rangFrom && p.ring == rangRing && ms - rangAt < SAME_RING_MS;
      if (!again) {
        rang = ringing = true;
        rangFrom = p.from;
        rangRing = p.ring;
        rangAt = ms;
      }
    } else if (p.type == ANSWER) {
      if (state == WAITING && p.to == me && p.ring == ring) {
        state = HEARD;
        shownAt = ms;
      }
    }
  }

  void tick(uint32_t ms) {                       // call this often
    if (state == WAITING && ms - sentAt >= RETRY_MS) {
      if (tries < TRIES) {
        tries++;
        sentAt = ms;
        push(RING, ring, 0);
      } else {
        state = NOBODY;
        shownAt = ms;
      }
    }
    if ((state == HEARD && ms - shownAt >= SHOW_OK_MS) || (state == NOBODY && ms - shownAt >= SHOW_FAIL_MS)) state = IDLE;
    if (ringing && ms - rangAt >= RING_MS) ringing = false;
    if (!saidHello || ms - helloAt >= HELLO_MS) {
      saidHello = true;
      helloAt = ms;
      push(HELLO, 0, 0);
    }
  }

  // ---- what to do about it ----
  bool takePacket(Packet &p) {                   // a message to send, if there is one
    if (!waiting) return false;
    p = out[0];
    waiting--;
    memmove(out, out + 1, sizeof(Packet) * waiting);
    return true;
  }

  bool buzzer(uint32_t ms) const {
    if (ringing) return (ms - rangAt) % 600 < 400;                    // three long beeps: someone rings
    if (state == NOBODY) {                                            // two chirps: nobody heard you
      const uint32_t t = ms - shownAt;
      return t < 80 || (t >= 200 && t < 280);
    }
    return false;
  }

  bool light(uint32_t ms) const {
    if (state == WAITING || state == HEARD || ringing) return true;
    if (state == NOBODY) return ((ms - shownAt) / 100) % 2 == 0;
    if (quiet(ms)) return ms % 2000 < 100;                            // a short wink: the other side is silent
    return false;
  }

  bool quiet(uint32_t ms) const { return heard ? ms - heardAt >= QUIET_MS : ms >= QUIET_MS; }
  bool heardYet() const { return heard; }                             // has the other side said anything since we started?
  bool isRinging() const { return ringing; }
  bool wasHeard() const { return state == HEARD; }
  bool nobodyAnswered() const { return state == NOBODY; }
  bool isWaiting() const { return state == WAITING; }

 private:
  enum State { IDLE, WAITING, HEARD, NOBODY };

  void push(Type type, uint16_t which, uint32_t to) {
    if (waiting == QUEUE) return;                // full: drop it, a ring is sent again anyway
    Packet &p = out[waiting++];
    memcpy(p.magic, "CB1", 3);
    p.type = type;
    p.house = house;
    p.ring = which;
    p.from = me;
    p.to = to;
  }

  static const int QUEUE = 6;
  const uint16_t house;
  const uint32_t me;
  uint16_t ring;
  State state = IDLE;
  int tries = 0;
  uint32_t sentAt = 0, shownAt = 0;
  bool rang = false, ringing = false;
  uint32_t rangFrom = 0, rangAt = 0;
  uint16_t rangRing = 0;
  bool heard = false, saidHello = false;
  uint32_t heardAt = 0, helloAt = 0;
  Packet out[QUEUE];
  int waiting = 0;
};

}  // namespace bell
