// The list of addresses that Site Watch tries, and what counts as a good answer.
// No Arduino code in here, so the same file runs in the test on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

#include "down_logic.h"

namespace sites {

const int MAX_SITES = 6;
const int MAX_NAME = 72;      // bytes. That is 24 letters in Bangla, which takes three bytes a letter
const int MAX_URL = 120;

struct Site { char name[MAX_NAME + 1]; char url[MAX_URL + 1]; };

// Letters that would break the saved list or the page's data.
inline bool plain(const char *s) {
  for (; *s; s++) if ((unsigned char)*s < 0x20 || *s == '"' || *s == '\\' || *s == 0x7f) return false;
  return true;
}

inline bool urlOk(const char *u) {
  const size_t n = strlen(u);
  if (n > (size_t)MAX_URL || !plain(u) || strchr(u, ' ')) return false;
  const char *host = !strncmp(u, "http://", 7) ? u + 7 : !strncmp(u, "https://", 8) ? u + 8 : nullptr;
  if (!host) return false;
  const size_t h = strcspn(host, "/:?#");
  return h > 0 && !strchr(host, '@');      // no user name or password inside an address
}

inline bool nameOk(const char *s) { const size_t n = strlen(s); return n > 0 && n <= (size_t)MAX_NAME && plain(s) && !strchr(s, '\t'); }

// A web server that answers at all, even with "moved", is up. Errors from 400 on are not.
inline bool goodAnswer(int code) { return code >= 200 && code < 400; }

struct List {
  Site site[MAX_SITES];
  int count = 0;

  bool add(const char *name, const char *url) {
    if (count == MAX_SITES || !nameOk(name) || !urlOk(url)) return false;
    strcpy(site[count].name, name);
    strcpy(site[count].url, url);
    count++;
    return true;
  }
  bool remove(int i) {
    if (i < 0 || i >= count) return false;
    memmove(site + i, site + i + 1, sizeof(Site) * (size_t)(count - i - 1));
    count--;
    return true;
  }
  // Saved as text: one address per line, name, a tab, then the address.
  size_t write(char *out, size_t room) const {
    size_t n = 0;
    for (int i = 0; i < count; i++) {
      const size_t need = strlen(site[i].name) + strlen(site[i].url) + 2;
      if (n + need + 1 > room) break;
      n += (size_t)sprintf(out + n, "%s\t%s\n", site[i].name, site[i].url);
    }
    if (room) out[n] = 0;
    return n;
  }
  void read(const char *text) {
    count = 0;
    while (*text && count < MAX_SITES) {
      const char *end = strchr(text, '\n');
      const size_t len = end ? (size_t)(end - text) : strlen(text);
      const char *tab = (const char *)memchr(text, '\t', len);
      if (tab) {
        char name[MAX_NAME + 1], url[MAX_URL + 1];
        const size_t a = (size_t)(tab - text), b = len - a - 1;
        if (a <= (size_t)MAX_NAME && b <= (size_t)MAX_URL) {
          memcpy(name, text, a); name[a] = 0;
          memcpy(url, tab + 1, b); url[b] = 0;
          add(name, url);
        }
      }
      if (!end) break;
      text = end + 1;
    }
  }
};

// Address number `i` was taken off the list: its outages go, and the numbers above it move down.
inline void forget(downlog::Log &log, uint32_t i) {
  int keep = 0;
  for (int k = 0; k < log.count; k++) {
    if (log.list[k].what == i) continue;
    log.list[keep] = log.list[k];
    if (log.list[keep].what > i) log.list[keep].what--;
    keep++;
  }
  log.count = keep;
  keep = 0;
  for (int k = 0; k < log.waiting; k++) {
    if (log.wait[k].what == i) continue;
    log.wait[keep] = log.wait[k];
    if (log.wait[keep].what > i) log.wait[keep].what--;
    keep++;
  }
  log.waiting = keep;
}

}  // namespace sites
