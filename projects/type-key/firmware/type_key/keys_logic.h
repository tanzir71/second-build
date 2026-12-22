// Which key makes which letter, and the texts that Type Key keeps.
// No Arduino code in here, so the same file runs in the test on a computer.
//
// A keyboard does not send letters. It sends the number of a key, and whether Shift is down. The
// computer turns that into a letter with the layout it is set to. This table is for the US layout.
#pragma once
#include <stdint.h>
#include <string.h>

namespace keys {

const int SLOTS = 4;          // texts 1 to 4: one, two, three or four presses
const int MAX_TEXT = 160;     // letters in one text

// Finds the key for one character. Returns false for anything a US keyboard cannot type, such as "é" or Bangla.
inline bool keyFor(char c, uint8_t &key, bool &shift) {
  shift = false;
  if (c >= 'a' && c <= 'z') { key = (uint8_t)(0x04 + c - 'a'); return true; }
  if (c >= 'A' && c <= 'Z') { key = (uint8_t)(0x04 + c - 'A'); shift = true; return true; }
  if (c >= '1' && c <= '9') { key = (uint8_t)(0x1E + c - '1'); return true; }
  if (c == '0') { key = 0x27; return true; }
  if (c == '\n') { key = 0x28; return true; }                       // Enter
  if (c == '\t') { key = 0x2B; return true; }                       // Tab
  if (c == ' ') { key = 0x2C; return true; }
  static const char plain[] = "-=[]\\ ;'`,./";                      // keys 0x2D to 0x38. 0x32 is not on a US keyboard
  static const char shifted[] = "_+{}| :\"~<>?";
  static const char digits[] = "!@#$%^&*()";                        // Shift with 1 to 0
  for (int i = 0; plain[i]; i++) {
    if (i == 5) continue;
    if (c == plain[i]) { key = (uint8_t)(0x2D + i); return true; }
    if (c == shifted[i]) { key = (uint8_t)(0x2D + i); shift = true; return true; }
  }
  for (int i = 0; digits[i]; i++) if (c == digits[i]) { key = (uint8_t)(0x1E + i); shift = true; return true; }
  return false;
}

// Turns what was typed over USB into the text to keep: "\n" becomes Enter, "\t" Tab, "\\" one backslash.
// Returns the length, or -1 when the text is too long or has a character that cannot be typed.
inline int prepare(const char *typed, char *out) {
  int n = 0;
  for (const char *p = typed; *p; p++) {
    char c = *p;
    if (c == '\\' && p[1]) {
      p++;
      c = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p == '\\' ? '\\' : 0;
      if (!c) return -1;
    }
    uint8_t key; bool shift;
    if (n == MAX_TEXT || !keyFor(c, key, shift)) return -1;
    out[n++] = c;
  }
  out[n] = 0;
  return n;
}

// The other way round, to show a kept text on one line.
inline void show(const char *text, char *out) {
  for (; *text; text++) {
    if (*text == '\n') { *out++ = '\\'; *out++ = 'n'; }
    else if (*text == '\t') { *out++ = '\\'; *out++ = 't'; }
    else if (*text == '\\') { *out++ = '\\'; *out++ = '\\'; }
    else *out++ = *text;
  }
  *out = 0;
}

}  // namespace keys
