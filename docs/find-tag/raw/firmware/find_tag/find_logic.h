// The rules of Find Tag, with nothing in them that needs a board: reading a key that was typed in,
// and building the Bluetooth message. test/test_find.cpp runs them on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

namespace findtag {

const int KEY_BYTES = 28;       // the public half of a P-224 key pair: its x coordinate
const int ADVERT_BYTES = 31;

static inline int hexDigit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static inline int base64Digit(char c) {
  return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1;
}

// Reads a key as 56 hex digits, or as base64 (38 letters, with or without the two = at the end).
// False when it is neither, or when it is the wrong length. Spaces around it are allowed.
static inline bool readKey(const char *text, uint8_t key[KEY_BYTES]) {
  if (!text) return false;
  while (*text == ' ' || *text == '\t') text++;
  size_t n = strlen(text);
  while (n && (text[n - 1] == ' ' || text[n - 1] == '\t' || text[n - 1] == '\r' || text[n - 1] == '\n')) n--;
  uint8_t out[KEY_BYTES];
  if (n == KEY_BYTES * 2) {
    for (int i = 0; i < KEY_BYTES; i++) {
      const int a = hexDigit(text[i * 2]), b = hexDigit(text[i * 2 + 1]);
      if (a < 0 || b < 0) return false;
      out[i] = (uint8_t)(a << 4 | b);
    }
  } else {
    while (n && text[n - 1] == '=') n--;
    if (n != 38) return false;                 // 28 bytes are 37.3 letters: 38, and the last one carries 4 spare bits
    uint32_t acc = 0;
    int bits = 0, at = 0;
    for (size_t i = 0; i < n; i++) {
      const int v = base64Digit(text[i]);
      if (v < 0) return false;
      acc = acc << 6 | (uint32_t)v;
      bits += 6;
      if (bits >= 8) {
        bits -= 8;
        if (at == KEY_BYTES) return false;
        out[at++] = (uint8_t)(acc >> bits);
      }
    }
    if (at != KEY_BYTES || (acc & ((1u << bits) - 1))) return false;    // spare bits must be zero
  }
  bool any = false;
  for (int i = 0; i < KEY_BYTES; i++) any |= out[i] != 0;
  if (!any) return false;                      // 28 zero bytes is not a key
  memcpy(key, out, KEY_BYTES);
  return true;
}

// The Bluetooth address the tag sends from: the first six bytes of the key, marked as a fixed random address.
static inline void address(const uint8_t key[KEY_BYTES], uint8_t out[6]) {
  memcpy(out, key, 6);
  out[0] |= 0xC0;
}

// The 31 bytes the tag sends. This is the message of a Find My tracker that is away from its owner.
// "battery" is 0 full, 1 medium, 2 low, 3 nearly empty. A board on a charger says 0.
static inline void advert(const uint8_t key[KEY_BYTES], uint8_t battery, uint8_t out[ADVERT_BYTES]) {
  out[0] = 0x1e;                               // 30 bytes follow
  out[1] = 0xff;                               // data of one maker
  out[2] = 0x4c; out[3] = 0x00;                // Apple
  out[4] = 0x12; out[5] = 0x19;                // offline finding, 25 bytes
  out[6] = (uint8_t)((battery & 3) << 6);      // state
  memcpy(out + 7, key + 6, 22);                // the rest of the key: the first six bytes are the address
  out[29] = key[0] >> 6;                       // the two bits the address had to give up
  out[30] = 0x00;                              // hint
}

// Puts the key back together from what was sent, as a phone that hears the tag does.
static inline void keyFrom(const uint8_t addr[6], const uint8_t adv[ADVERT_BYTES], uint8_t key[KEY_BYTES]) {
  memcpy(key, addr, 6);
  key[0] = (uint8_t)((addr[0] & 0x3f) | (adv[29] << 6));
  memcpy(key + 6, adv + 7, 22);
}

static inline void hexOf(const uint8_t *p, int n, char *out) {
  static const char D[] = "0123456789abcdef";
  for (int i = 0; i < n; i++) { out[i * 2] = D[p[i] >> 4]; out[i * 2 + 1] = D[p[i] & 15]; }
  out[n * 2] = 0;
}

}  // namespace findtag
