// The texts Clip Box keeps, and how they are written out so that a browser reads them back exactly.
// No Arduino code in here, so the same file runs in the test on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace clip {

const int MAX_CLIPS = 6;
const int MAX_BYTES = 2000;      // one text. About a page of English, or 650 Bangla letters

// How many bytes the character that starts at s takes, if it is a proper UTF-8 character. 0 if it is not.
inline int charLength(const uint8_t *s, size_t left) {
  if (!left) return 0;
  const uint8_t c = s[0];
  if (c < 0x80) return 1;
  int n = 0;
  uint32_t code = 0, least = 0;
  if ((c & 0xE0) == 0xC0) { n = 2; code = c & 0x1F; least = 0x80; }
  else if ((c & 0xF0) == 0xE0) { n = 3; code = c & 0x0F; least = 0x800; }
  else if ((c & 0xF8) == 0xF0) { n = 4; code = c & 0x07; least = 0x10000; }
  else return 0;
  if ((size_t)n > left) return 0;
  for (int i = 1; i < n; i++) {
    if ((s[i] & 0xC0) != 0x80) return 0;
    code = code << 6 | (s[i] & 0x3F);
  }
  if (code < least || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) return 0;   // not the shortest form, too large, or half a pair
  return n;
}

// Copies a text into `out`, which has room for MAX_BYTES + 1. Whatever comes in, what goes out is proper UTF-8:
// a broken byte becomes "?", a zero byte and most control characters are dropped, and a text that is too long
// is cut between two characters, never inside one. Returns the length.
inline size_t clean(const char *in, size_t n, char *out) {
  const uint8_t *s = (const uint8_t *)in;
  size_t o = 0;
  for (size_t i = 0; i < n;) {
    const int len = charLength(s + i, n - i);
    if (len == 0) { if (o + 1 > (size_t)MAX_BYTES) break; out[o++] = '?'; i++; continue; }
    if (len == 1 && (s[i] < 0x20 || s[i] == 0x7F) && s[i] != '\n' && s[i] != '\t') { i++; continue; }
    if (o + (size_t)len > (size_t)MAX_BYTES) break;
    memcpy(out + o, s + i, (size_t)len);
    o += (size_t)len;
    i += (size_t)len;
  }
  while (o && (out[o - 1] == ' ' || out[o - 1] == '\n' || out[o - 1] == '\t')) o--;     // no empty lines at the end
  out[o] = 0;
  return o;
}

// Writes a cleaned text as a JSON string, quotes included. `room` is the size of `out`.
// The longest result is 6 bytes for each byte of text, plus 3. Returns the length, or 0 when there is not enough room.
inline size_t jsonText(const char *text, char *out, size_t room) {
  static const char hex[] = "0123456789abcdef";
  size_t o = 0;
  if (room < 3) return 0;
  out[o++] = '"';
  for (const uint8_t *s = (const uint8_t *)text; *s; s++) {
    if (o + 8 > room) return 0;
    if (*s == '"' || *s == '\\') { out[o++] = '\\'; out[o++] = (char)*s; }
    else if (*s == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
    else if (*s == '\t') { out[o++] = '\\'; out[o++] = 't'; }
    else if (*s < 0x20 || *s == 0x7F || *s == '<' || *s == '>' || *s == '&') {            // also the three signs a web page could trip over
      out[o++] = '\\'; out[o++] = 'u'; out[o++] = '0'; out[o++] = '0'; out[o++] = hex[*s >> 4]; out[o++] = hex[*s & 15];
    } else out[o++] = (char)*s;
  }
  out[o++] = '"';
  out[o] = 0;
  return o;
}

struct Clip { char text[MAX_BYTES + 1]; uint32_t at; };

struct Box {
  Clip clips[MAX_CLIPS];        // the newest is number 0
  int count = 0;

  // Puts a text in. The oldest falls out when the box is full. A text that is already in moves to the top.
  // False when nothing is left of the text after cleaning.
  bool put(const char *in, size_t n, uint32_t now) {
    static char fresh[MAX_BYTES + 1];
    if (!clean(in, n, fresh)) return false;
    int from = count < MAX_CLIPS ? count : MAX_CLIPS - 1;
    for (int i = 0; i < count; i++) if (!strcmp(clips[i].text, fresh)) { from = i; break; }
    if (from == count) count++;
    for (int i = from; i > 0; i--) clips[i] = clips[i - 1];
    strcpy(clips[0].text, fresh);
    clips[0].at = now;
    return true;
  }
  bool remove(int i) {
    if (i < 0 || i >= count) return false;
    for (int k = i + 1; k < count; k++) clips[k - 1] = clips[k];
    count--;
    memset(clips[count].text, 0, sizeof clips[count].text);      // nothing of it stays behind in the board
    return true;
  }
  void clear() { memset(clips, 0, sizeof clips); count = 0; }
};

}  // namespace clip
