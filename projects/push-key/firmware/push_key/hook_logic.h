// What Push Key sends, and what it does when a message does not get through.
// No Arduino code in here, so the same file runs in the test on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

namespace hook {

const int SLOTS = 3;           // 1: one press. 2: two presses. 3: a long hold
const int MAX_URL = 200;
const int MAX_TEXT = 120;      // bytes. That is 40 Bangla letters

struct Action { char url[MAX_URL + 1]; char text[MAX_TEXT + 1]; };

inline bool plain(const char *s) { for (; *s; s++) if ((unsigned char)*s < 0x20 || *s == 0x7F) return false; return true; }

// A web address: http or https, a host, no spaces, and no user name or password inside it.
inline bool urlOk(const char *u) {
  const size_t n = strlen(u);
  if (n > (size_t)MAX_URL || !plain(u) || strchr(u, ' ') || strchr(u, '"')) return false;
  const char *host = !strncmp(u, "http://", 7) ? u + 7 : !strncmp(u, "https://", 8) ? u + 8 : nullptr;
  if (!host) return false;
  const size_t h = strcspn(host, "/:?#");
  return h > 0 && !memchr(host, '@', h + strcspn(host + h, "/?#"));
}

// Reads what follows "set " over USB: a number, a web address, and then the text to send, which may be empty.
// "2 https://ntfy.sh/my-topic Dinner is ready" gives slot 1 (counted from 0), the address and the text.
inline bool parseSet(const char *line, int &slot, Action &a) {
  if (line[0] < '1' || line[0] >= '1' + SLOTS || line[1] != ' ') return false;
  const char *url = line + 2;
  while (*url == ' ') url++;
  const size_t n = strcspn(url, " ");
  if (n == 0 || n > (size_t)MAX_URL) return false;
  Action made;
  memcpy(made.url, url, n);
  made.url[n] = 0;
  const char *text = url + n;
  while (*text == ' ') text++;
  size_t t = strlen(text);
  while (t && text[t - 1] == ' ') t--;
  if (t > (size_t)MAX_TEXT || !urlOk(made.url)) return false;
  memcpy(made.text, text, t);
  made.text[t] = 0;
  if (!plain(made.text)) return false;
  slot = line[0] - '1';
  a = made;
  return true;
}

// The other end said yes: any answer from 200 to 299.
inline bool goodAnswer(int code) { return code >= 200 && code < 300; }

// Presses wait here until they are sent. One that fails is tried again after 5, 20 and 60 seconds, then given up.
const int WAITING = 6, TRIES = 4;
const uint32_t AGAIN_AFTER[TRIES] = {0, 5, 20, 60};

struct Outbox {
  struct Item { uint8_t slot, tries; uint32_t at; } item[WAITING];
  int count = 0;
  uint32_t sent = 0, lost = 0;

  // A new press. False when six are waiting already: that press is not kept.
  bool add(int slot, uint32_t now) {
    if (slot < 0 || slot >= SLOTS || count == WAITING) return false;
    item[count++] = {(uint8_t)slot, 0, now};
    return true;
  }
  // The slot to send now, or -1. Always the oldest one first, so messages arrive in the order of the presses.
  int due(uint32_t now) const { return count && (int32_t)(now - item[0].at) >= 0 ? item[0].slot : -1; }
  // Tell it how the try went. Returns true when that press is finished, sent or given up.
  bool done(bool ok, uint32_t now) {
    if (!count) return true;
    if (!ok && ++item[0].tries < TRIES) { item[0].at = now + AGAIN_AFTER[item[0].tries]; return false; }
    if (ok) sent++; else lost++;
    for (int i = 1; i < count; i++) item[i - 1] = item[i];
    count--;
    return true;
  }
};

}  // namespace hook
