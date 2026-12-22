// The few MQTT messages Blue Bridge needs, written out by hand: say hello, publish, keep alive.
// MQTT version 3.1.1, quality level 0 only. test/test_bridge.cpp checks every byte.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace mqtt {

// Writes the length field of a message. Gives how many bytes it took, 1 to 4.
static inline size_t lengthField(uint8_t *out, size_t value) {
  size_t n = 0;
  do {
    uint8_t b = value % 128;
    value /= 128;
    if (value) b |= 0x80;
    out[n++] = b;
  } while (value && n < 4);
  return n;
}

struct Writer {
  uint8_t *out;
  size_t cap, n = 0;
  bool ok = true;
  Writer(uint8_t *o, size_t c) : out(o), cap(c) {}
  void byte(uint8_t b) { if (n < cap) out[n++] = b; else ok = false; }
  void bytes(const void *p, size_t len) { if (len <= cap - n) { memcpy(out + n, p, len); n += len; } else ok = false; }
  void text(const char *t) { const size_t len = strlen(t); if (len > 65535) { ok = false; return; } byte((uint8_t)(len >> 8)); byte((uint8_t)len); bytes(t, len); }
};

// The first message. With a "last will": if the board vanishes, the broker itself says so on willTopic.
// Gives the length, or 0 when it does not fit.
static inline size_t connect(uint8_t *out, size_t cap, const char *clientId, const char *user, const char *pass, uint16_t keepAlive, const char *willTopic, const char *willText) {
  uint8_t body[320];
  Writer w(body, sizeof body);
  w.text("MQTT");
  w.byte(4);                                                   // version 3.1.1
  uint8_t flags = 0x02;                                        // a clean session
  if (willTopic) flags |= 0x04 | 0x20;                         // a will, and the broker keeps it for late listeners
  if (user && *user) flags |= 0x80;
  if (user && *user && pass && *pass) flags |= 0x40;
  w.byte(flags);
  w.byte((uint8_t)(keepAlive >> 8));
  w.byte((uint8_t)keepAlive);
  w.text(clientId);
  if (willTopic) { w.text(willTopic); w.text(willText ? willText : ""); }
  if (flags & 0x80) w.text(user);
  if (flags & 0x40) w.text(pass);
  if (!w.ok || cap < w.n + 5) return 0;
  size_t n = 0;
  out[n++] = 0x10;
  n += lengthField(out + n, w.n);
  memcpy(out + n, body, w.n);
  return n + w.n;
}

// One message on one topic. "keep" asks the broker to hand it to listeners that come later too.
static inline size_t publish(uint8_t *out, size_t cap, const char *topic, const char *payload, size_t len, bool keep) {
  const size_t t = strlen(topic);
  if (t == 0 || t > 65535 || cap < 5 + 2 + t + len) return 0;
  for (size_t i = 0; i < t; i++)
    if (topic[i] == '#' || topic[i] == '+') return 0;           // these two are for listening only
  size_t n = 0;
  out[n++] = keep ? 0x31 : 0x30;
  n += lengthField(out + n, 2 + t + len);
  out[n++] = (uint8_t)(t >> 8);
  out[n++] = (uint8_t)t;
  memcpy(out + n, topic, t);
  n += t;
  memcpy(out + n, payload, len);
  return n + len;
}

static inline size_t ping(uint8_t out[2]) { out[0] = 0xC0; out[1] = 0x00; return 2; }

// The broker's answer to the first message. 0: welcome. 1 to 5: refused, and why. -1: not that answer, or not all of it yet.
static inline int connack(const uint8_t *in, size_t n) {
  if (n < 4 || in[0] != 0x20 || in[1] != 0x02) return -1;
  return in[3] <= 5 ? in[3] : -1;
}

static inline const char *refusal(int code) {
  return code == 1 ? "the broker does not speak this version" : code == 2 ? "the broker does not like the name of this board" : code == 3 ? "the broker is not ready"
       : code == 4 ? "wrong user name or password" : code == 5 ? "this user may not connect" : "no answer";
}

}  // namespace mqtt
