// The rules of Air Serial, with nothing in them that needs a board: keeping the last part of what was
// heard, and turning bytes into text a web page can take. test/test_serial.cpp runs them on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace air {

const size_t KEEP = 16384;        // this many of the newest bytes are kept
const size_t SEND_MOST = 512;     // the most that one "send" takes

const uint32_t SPEEDS[] = {300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 74880, 115200, 230400, 460800, 921600};
static inline bool speedOk(uint32_t baud) {
  for (uint32_t s : SPEEDS)
    if (s == baud) return true;
  return false;
}

// Every byte gets a number: the first one heard is 0. The page asks "from number N on", so it never
// gets a byte twice and knows when it missed some.
struct Ring {
  uint8_t buf[KEEP];
  uint64_t total = 0;                                        // how many bytes were ever taken in

  void push(const uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) buf[(total++) % KEEP] = p[i]; }
  uint64_t oldest() const { return total > KEEP ? total - KEEP : 0; }
  // Copies bytes from number "from" on. "start" is the number of the first byte copied: later than asked
  // when the old ones are gone already.
  size_t read(uint64_t from, uint8_t *out, size_t cap, uint64_t &start) const {
    start = from < oldest() ? oldest() : from > total ? total : from;
    size_t n = 0;
    for (uint64_t i = start; i < total && n < cap; i++) out[n++] = buf[i % KEEP];
    return n;
  }
};

// Bytes as the inside of a JSON string. Plain letters stay. Everything else becomes \u00XX, so that
// each byte is exactly one sign on the page and nothing is lost. Gives the length, or 0 when it does not fit.
static inline size_t jsonText(const uint8_t *in, size_t n, char *out, size_t cap) {
  size_t o = 0;
  for (size_t i = 0; i < n; i++) {
    const uint8_t b = in[i];
    if (o + 7 > cap) return 0;
    if (b == '"' || b == '\\') { out[o++] = '\\'; out[o++] = (char)b; }
    else if (b >= 0x20 && b < 0x7F) out[o++] = (char)b;
    else o += (size_t)snprintf(out + o, cap - o, "\\u%04x", b);
  }
  if (o >= cap) return 0;
  out[o] = 0;
  return o;
}

// What goes after a line a person sends: nothing, a line feed, a carriage return, or both.
static inline size_t ending(const char *name, uint8_t out[2]) {
  if (!strcmp(name, "lf")) { out[0] = '\n'; return 1; }
  if (!strcmp(name, "cr")) { out[0] = '\r'; return 1; }
  if (!strcmp(name, "crlf")) { out[0] = '\r'; out[1] = '\n'; return 2; }
  return 0;
}

// "48 65 6c 6c 6f" or "48656c6c6f" becomes bytes. -1 when it is not pairs of hex digits, or too long.
static inline int hexBytes(const char *text, uint8_t *out, size_t cap) {
  size_t n = 0;
  int half = -1;
  for (; *text; text++) {
    const char c = *text;
    if (c == ' ' || c == ',' || c == '\t') { if (half >= 0) return -1; continue; }
    const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    if (v < 0) return -1;
    if (half < 0) { half = v; continue; }
    if (n == cap) return -1;
    out[n++] = (uint8_t)(half << 4 | v);
    half = -1;
  }
  return half >= 0 ? -1 : (int)n;
}

}  // namespace air
