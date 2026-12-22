// The wake-up message and the list of computers.
// No Arduino code in here, so the same file runs in the test on a computer.
//
// A computer that is off still listens on its network socket for one message: six bytes of FF,
// then its own hardware address sixteen times. That message is called a magic packet.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace wake {

const int MAX_PCS = 8;
const int MAX_NAME = 72;      // bytes. That is 24 letters in Bangla, which takes three bytes a letter
const int PACKET = 102;       // 6 + 16 * 6 bytes

struct Pc { char name[MAX_NAME + 1]; uint8_t mac[6]; };

inline int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// Reads a hardware address written as AA:BB:CC:DD:EE:FF, aa-bb-cc-dd-ee-ff, aabb.ccdd.eeff or aabbccddeeff.
// Refuses the address of nobody (all zeros) and of everybody (all FF).
inline bool parseMac(const char *text, uint8_t mac[6]) {
  int digits = 0;
  uint8_t out[6] = {0, 0, 0, 0, 0, 0};
  for (const char *p = text; *p; p++) {
    if (*p == ':' || *p == '-' || *p == '.' || *p == ' ') continue;
    const int v = hexValue(*p);
    if (v < 0 || digits == 12) return false;
    out[digits / 2] = (uint8_t)(out[digits / 2] << 4 | v);
    digits++;
  }
  if (digits != 12) return false;
  bool zeros = true, ones = true;
  for (int i = 0; i < 6; i++) { zeros &= out[i] == 0; ones &= out[i] == 0xff; }
  if (zeros || ones) return false;
  memcpy(mac, out, 6);
  return true;
}

inline void macText(const uint8_t mac[6], char out[18]) {
  snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

inline void magicPacket(const uint8_t mac[6], uint8_t out[PACKET]) {
  memset(out, 0xff, 6);
  for (int i = 0; i < 16; i++) memcpy(out + 6 + i * 6, mac, 6);
}

// The address that reaches every machine on this network: 192.168.1.20 with mask 255.255.255.0 gives 192.168.1.255.
inline uint32_t broadcastOf(uint32_t ip, uint32_t mask) { return ip | ~mask; }

inline bool nameOk(const char *s) {
  const size_t n = strlen(s);
  if (n == 0 || n > (size_t)MAX_NAME) return false;
  for (; *s; s++) if ((unsigned char)*s < 0x20 || *s == '"' || *s == '\\' || *s == 0x7f) return false;
  return true;
}

struct List {
  Pc pc[MAX_PCS];
  int count = 0;

  bool add(const char *name, const char *macAsText) {
    uint8_t mac[6];
    if (count == MAX_PCS || !nameOk(name) || !parseMac(macAsText, mac)) return false;
    strcpy(pc[count].name, name);
    memcpy(pc[count].mac, mac, 6);
    count++;
    return true;
  }
  bool remove(int i) {
    if (i < 0 || i >= count) return false;
    memmove(pc + i, pc + i + 1, sizeof(Pc) * (size_t)(count - i - 1));
    count--;
    return true;
  }
  // Saved as text: one computer per line, name, a tab, then the address.
  size_t write(char *out, size_t room) const {
    size_t n = 0;
    for (int i = 0; i < count; i++) {
      char mac[18];
      macText(pc[i].mac, mac);
      if (n + strlen(pc[i].name) + 20 > room) break;
      n += (size_t)sprintf(out + n, "%s\t%s\n", pc[i].name, mac);
    }
    if (room) out[n] = 0;
    return n;
  }
  void read(const char *text) {
    count = 0;
    while (*text && count < MAX_PCS) {
      const char *end = strchr(text, '\n');
      const size_t len = end ? (size_t)(end - text) : strlen(text);
      const char *tab = (const char *)memchr(text, '\t', len);
      if (tab) {
        char name[MAX_NAME + 1], mac[24];
        const size_t a = (size_t)(tab - text), b = len - a - 1;
        if (a <= (size_t)MAX_NAME && b < sizeof mac) {
          memcpy(name, text, a); name[a] = 0;
          memcpy(mac, tab + 1, b); mac[b] = 0;
          add(name, mac);
        }
      }
      if (!end) break;
      text = end + 1;
    }
  }
};

}  // namespace wake
