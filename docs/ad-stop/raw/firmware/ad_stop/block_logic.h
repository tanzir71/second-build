// Ad Stop: the rules, with no Arduino in them, so they can be checked on a computer.
// What a DNS question looks like, which names are stopped, how the big list sits in flash,
// and how an answer finds its way back to the device that asked.
#pragma once
#include <stdint.h>
#include <string.h>

namespace adstop {

const int MAX_NAME = 253;
const int MAX_PACKET = 1460;
const uint16_t TYPE_A = 1, TYPE_AAAA = 28, CLASS_IN = 1;
const uint32_t STOP_SECONDS = 60;      // how long a device may remember a stopped answer

// Why a name got the answer it got.
enum Why : uint8_t { PASSED = 0, ALLOWED_BY_YOU = 1, STOPPED_BY_YOU = 2, STOPPED_SHORT = 3, STOPPED_BIG = 4, NO_SUCH_NAME = 5 };
inline bool stops(uint8_t why) { return why == STOPPED_BY_YOU || why == STOPPED_SHORT || why == STOPPED_BIG || why == NO_SUCH_NAME; }

inline bool nameChar(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; }

// Makes a typed or listed name tidy: small letters, no dot at the end. Only letters, digits, - and _ may be in it.
// `out` needs MAX_NAME + 1 bytes. Returns the length, or 0 when it is not a name.
inline int tidy(const char *in, char *out) {
  while (*in == ' ' || *in == '\t') in++;
  int n = 0, label = 0;
  for (; *in && *in != ' ' && *in != '\t' && *in != '\r' && *in != '\n'; in++) {
    char c = *in;
    if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    if (c == '.') {
      if (label == 0) return 0;                    // a dot first, or two dots in a row
      label = 0;
    } else if (!nameChar(c) || ++label > 63) {
      return 0;
    }
    if (n >= MAX_NAME) return 0;
    out[n++] = c;
  }
  if (n && out[n - 1] == '.') n--;
  out[n] = 0;
  return n;
}

inline bool endsWith(const char *name, const char *tail) {
  const size_t n = strlen(name), t = strlen(tail);
  return n >= t && memcmp(name + n - t, tail, t) == 0;
}

// A name that may go on a list: it has a dot, and it is not a name for this computer or this home.
inline bool worthListing(const char *name) {
  return strchr(name, '.') && !endsWith(name, ".localdomain") && !endsWith(name, ".local") && !endsWith(name, ".localhost");
}

// A number that stands for a name. Two names almost never share one.
inline uint64_t mark(const char *name) {
  uint64_t h = 1469598103934665603ULL;
  for (; *name; name++) { h ^= (uint8_t)*name; h *= 1099511628211ULL; }
  h ^= h >> 33; h *= 0xff51afd7ed558ccdULL; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ULL; h ^= h >> 33;
  return h;
}

// ---------------------------------------------------------------- one DNS question

struct Question {
  uint16_t id = 0, type = 0, klass = 0;
  bool rd = false;
  int end = 0;                         // where the question ends in the packet
  char name[MAX_NAME + 1] = {0};
};

// Reads a plain question from a device: one name, in ordinary letters. False for everything else.
// What it cannot read is passed on untouched and never shown on the page.
inline bool readQuestion(const uint8_t *p, int n, Question &q) {
  if (n < 17 || n > MAX_PACKET) return false;
  if (p[2] & 0x80) return false;                   // an answer, not a question
  if ((p[2] >> 3) & 0x0F) return false;            // not the ordinary kind of question
  if (p[4] != 0 || p[5] != 1) return false;        // exactly one question
  if (p[6] | p[7] | p[8] | p[9]) return false;     // a question carries no answers
  q.id = (uint16_t)(p[0] << 8 | p[1]);
  q.rd = (p[2] & 0x01) != 0;
  int at = 12, len = 0;
  for (;;) {
    if (at >= n) return false;
    const int l = p[at++];
    if (l == 0) break;
    if (l > 63 || at + l > n) return false;        // no short cuts inside a question
    if (len) {
      if (len >= MAX_NAME) return false;
      q.name[len++] = '.';
    }
    for (int i = 0; i < l; i++) {
      char c = (char)p[at + i];
      if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
      if (!nameChar(c) || len >= MAX_NAME) return false;
      q.name[len++] = c;
    }
    at += l;
  }
  q.name[len] = 0;
  if (at + 4 > n) return false;
  q.type = (uint16_t)(p[at] << 8 | p[at + 1]);
  q.klass = (uint16_t)(p[at + 2] << 8 | p[at + 3]);
  q.end = at + 4;
  return true;
}

// Writes the answer for a stopped name into `out`. For an address question it says 0.0.0.0, or :: for IPv6.
// For every other kind of question it says: there is nothing of that kind. With `noSuchName` it says the name does not exist.
// Returns the length, or 0 when there is no room.
inline int stopReply(const uint8_t *ask, const Question &q, bool noSuchName, uint8_t *out, int room) {
  const bool address = !noSuchName && q.klass == CLASS_IN && (q.type == TYPE_A || q.type == TYPE_AAAA);
  const int data = q.type == TYPE_A ? 4 : 16;
  const int size = q.end + (address ? 12 + data : 0);
  if (q.end < 17 || size > room) return 0;
  memcpy(out, ask, q.end);
  out[2] = (uint8_t)(0x80 | (q.rd ? 0x01 : 0));    // an answer, to an ordinary question
  out[3] = (uint8_t)(0x80 | (noSuchName ? 3 : 0)); // "I look names up for you", and the result
  out[4] = 0; out[5] = 1;
  out[6] = 0; out[7] = (uint8_t)(address ? 1 : 0);
  out[8] = out[9] = out[10] = out[11] = 0;
  if (!address) return size;
  uint8_t *a = out + q.end;
  a[0] = 0xC0; a[1] = 0x0C;                        // the name: the same as in the question
  a[2] = (uint8_t)(q.type >> 8); a[3] = (uint8_t)q.type;
  a[4] = 0; a[5] = 1;
  a[6] = (uint8_t)(STOP_SECONDS >> 24); a[7] = (uint8_t)(STOP_SECONDS >> 16); a[8] = (uint8_t)(STOP_SECONDS >> 8); a[9] = (uint8_t)STOP_SECONDS;
  a[10] = 0; a[11] = (uint8_t)data;
  memset(a + 12, 0, data);
  return size;
}

// A device may say that it can take a very long answer. We can pass on 1460 bytes at most, so the question goes on
// asking for no more than 1232 bytes, which is what DNS services are advised to send anyway.
const int LONGEST_ANSWER = 1232;
inline bool fitAnswer(uint8_t *p, int n, const Question &q) {
  const int at = q.end;                            // the note about sizes comes right after the question, when there is one
  if (p[10] != 0 || p[11] != 1 || at + 11 > n || p[at] != 0 || p[at + 1] != 0 || p[at + 2] != 41) return false;
  if ((p[at + 3] << 8 | p[at + 4]) <= LONGEST_ANSWER) return false;
  p[at + 3] = (uint8_t)(LONGEST_ANSWER >> 8);
  p[at + 4] = (uint8_t)LONGEST_ANSWER;
  return true;
}

// ---------------------------------------------------------------- lists kept as text

// True when `name`, or a name above it, is in `list`. The list is text with a line break or a space between names.
// So "ads.example.com" on the list also stops "x.ads.example.com", and not "example.com".
inline bool underAny(const char *name, const char *list) {
  const int n = (int)strlen(name);
  for (const char *t = list; *t;) {
    while (*t == '\n' || *t == ' ' || *t == '\r') t++;
    const char *e = t;
    while (*e && *e != '\n' && *e != ' ' && *e != '\r') e++;
    const int l = (int)(e - t);
    if (l && l <= n && memcmp(name + n - l, t, l) == 0 && (l == n || name[n - l - 1] == '.')) return true;
    t = e;
  }
  return false;
}

inline int countNames(const char *list) {
  int n = 0;
  for (const char *t = list; *t;) {
    while (*t == '\n' || *t == ' ' || *t == '\r') t++;
    if (!*t) break;
    n++;
    while (*t && *t != '\n' && *t != ' ' && *t != '\r') t++;
  }
  return n;
}

// Where `name` stands in `list` as a whole line, or nullptr.
inline const char *lineOf(const char *list, const char *name) {
  const size_t l = strlen(name);
  for (const char *t = list; *t;) {
    const char *e = strchr(t, '\n');
    const size_t len = e ? (size_t)(e - t) : strlen(t);
    if (len == l && memcmp(t, name, l) == 0) return t;
    if (!e) break;
    t = e + 1;
  }
  return nullptr;
}

// Your own two lists: one name on a line. `room` counts the closing zero.
inline bool addName(char *list, int room, const char *name) {
  const size_t have = strlen(list), l = strlen(name);
  if (!l || lineOf(list, name) || have + l + 2 > (size_t)room) return false;
  if (have) list[have] = '\n';
  memcpy(list + have + (have ? 1 : 0), name, l + 1);
  return true;
}

inline bool removeName(char *list, const char *name) {
  char *at = (char *)lineOf(list, name);
  if (!at) return false;
  const size_t l = strlen(name);
  if (at[l] == '\n') memmove(at, at + l + 1, strlen(at + l + 1) + 1);
  else if (at > list) at[-1] = 0;                  // it was the last line
  else at[0] = 0;                                  // it was the only line
  return true;
}

// ---------------------------------------------------------------- reading a public list

inline bool looksLikeAddress(const char *w) {
  if (strchr(w, ':')) return true;
  if (!*w) return false;
  for (; *w; w++)
    if (!((*w >= '0' && *w <= '9') || *w == '.')) return false;
  return true;
}

// Gives every name on one line of a public list to `each`. It reads hosts files ("0.0.0.0 ads.example.com"),
// plain lists with one name on a line, and lines of the form "||ads.example.com^".
// A line it does not understand gives nothing: better to miss an ad than to stop a real site.
template <class F> inline int listLine(const char *line, F each) {
  for (const char *c = line; *c; c++) {
    if (*c == '#' && c > line && c[-1] != ' ' && c[-1] != '\t') return 0;   // "site.com##.banner" is a rule about a page, not a name to stop
    if (*c == '#') break;
  }
  char word[MAX_NAME + 8], name[MAX_NAME + 1];
  int found = 0;
  const char *p = line;
  for (;;) {
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '#' || *p == '!' || *p == '\r' || *p == '\n') break;
    int n = 0;
    bool tooLong = false;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
      if (n < (int)sizeof word - 1) word[n++] = *p;
      else tooLong = true;
      p++;
    }
    word[n] = 0;
    if (tooLong) continue;
    char *w = word;
    if (w[0] == '|' && w[1] == '|') {
      w += 2;
      char *hat = strchr(w, '^');
      if (!hat || hat[1]) continue;                // a rule with conditions: not for us
      *hat = 0;
    }
    if (looksLikeAddress(w)) continue;             // the address in front of the names
    if (!tidy(w, name) || !worthListing(name)) continue;
    each((const char *)name);
    found++;
  }
  return found;
}

// Cuts a stream of bytes into lines. A line that is longer than the room is dropped whole.
template <int ROOM = 400> class Lines {
 public:
  template <class F> void feed(const uint8_t *d, int len, F line) {
    for (int i = 0; i < len; i++) {
      const char c = (char)d[i];
      if (c == '\n') {
        buf[n] = 0;
        if (!over && n) line((const char *)buf);
        n = 0;
        over = false;
      } else if (c != '\r' && c != 0) {
        if (n < ROOM) buf[n++] = c;
        else over = true;
      }
    }
  }
  template <class F> void end(F line) {
    buf[n] = 0;
    if (!over && n) line((const char *)buf);
    n = 0;
    over = false;
  }

 private:
  char buf[ROOM + 1];
  int n = 0;
  bool over = false;
};

// Takes the body out of an HTTP answer that comes in pieces ("chunked"): a line with a length in hex,
// that many bytes, a line break, and so on until a piece of length zero.
class Unchunk {
 public:
  // Gives the body bytes found in d[0..len) to `body(const uint8_t *, int)`. False when the stream is not what it should be.
  template <class F> bool feed(const uint8_t *d, int len, F body) {
    int i = 0;
    while (i < len) {
      if (state == DATA) {
        int take = len - i;
        if ((uint32_t)take > left) take = (int)left;
        body(d + i, take);
        i += take;
        left -= (uint32_t)take;
        if (!left) state = DATA_CR;
        continue;
      }
      const char c = (char)d[i++];
      switch (state) {
        case SIZE: {
          const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
          if (v >= 0 && digits < 7) { left = left * 16 + (uint32_t)v; digits++; }
          else if (v < 0 && digits && (c == ';' || c == ' ')) state = EXTRA;
          else if (c == '\r' && digits) state = SIZE_LF;
          else state = BROKEN;
          break;
        }
        case EXTRA: if (c == '\r') state = SIZE_LF; break;
        case SIZE_LF: state = c != '\n' ? BROKEN : left ? DATA : END; digits = 0; break;
        case DATA_CR: state = c == '\r' ? DATA_LF : BROKEN; break;
        case DATA_LF: state = c == '\n' ? SIZE : BROKEN; break;
        default: break;                                   // END: what follows the last piece is not ours
      }
      if (state == BROKEN) return false;
    }
    return state != BROKEN;
  }
  bool done() const { return state == END; }

 private:
  enum State : uint8_t { SIZE, EXTRA, SIZE_LF, DATA, DATA_CR, DATA_LF, END, BROKEN };
  State state = SIZE;
  uint32_t left = 0;
  int digits = 0;
};

// Reads "9.9.9.9" into four bytes. Nothing else is taken: no names, no spaces, no numbers above 255.
inline bool readIp(const char *s, uint8_t out[4]) {
  for (int k = 0; k < 4; k++) {
    int v = 0, digits = 0;
    while (*s >= '0' && *s <= '9') {
      v = v * 10 + (*s++ - '0');
      if (++digits > 3 || v > 255) return false;
    }
    if (!digits) return false;
    if (k < 3 && *s++ != '.') return false;
    out[k] = (uint8_t)v;
  }
  return *s == 0;
}

// An address a DNS service can have: not "this computer", not "everybody", and not the board itself.
inline bool usableService(const uint8_t ip[4], const uint8_t self[4]) {
  if (ip[0] == 0 || ip[0] == 127 || ip[0] >= 224) return false;
  return memcmp(ip, self, 4) != 0;
}

// ---------------------------------------------------------------- the big list, in flash

// One mark of 32 bits for each name, in a table. A list of 90,000 names takes 360 KB this way, and a look-up reads
// two or three marks. The flash holds two tables. A new list is written into the one that is not in use, and it
// takes over only when it is complete. So a power cut or a broken download leaves the old list at work.
//
// Hw gives:  uint32_t bytes()                      the size of the flash area
//            uint32_t look(uint32_t at)            the four bytes at `at`
//            bool put(uint32_t at, uint32_t v)     writes four bytes into erased flash
//            bool wipe(uint32_t from, uint32_t n)  erases; both are multiples of 4096
template <class Hw> class BigList {
 public:
  static const uint32_t MAGIC = 0x31534441, EMPTY = 0xFFFFFFFF, SECTOR = 4096;
  explicit BigList(Hw &h) : hw(h) {}

  // Looks for a complete list. Call once at the start.
  bool begin() {
    half = hw.bytes() / 2 / SECTOR * SECTOR;
    slots = half > SECTOR ? (half - SECTOR) / 4 : 0;
    live = -1; loading = -1; names = 0; made = 0; turn = 0; adding = 0;
    if (slots < 1024) return false;
    for (int k = 0; k < 2; k++) {
      uint32_t s, c, w;
      if (header(k, s, c, w) && (live < 0 || s > turn)) { live = k; turn = s; names = c; made = w; }
    }
    return live >= 0;
  }
  bool ready() const { return live >= 0; }
  uint32_t count() const { return live >= 0 ? names : 0; }
  uint32_t when() const { return live >= 0 ? made : 0; }
  uint32_t room() const { return slots / 4 * 3; }          // it stops at three quarters full, so look-ups stay short
  bool busy() const { return loading >= 0; }
  uint32_t loaded() const { return adding; }

  bool startLoad() {
    if (slots < 1024) return false;
    loading = live == 0 ? 1 : 0;
    adding = 0;
    if (!hw.wipe((uint32_t)loading * half, half)) { loading = -1; return false; }
    return true;
  }
  // 1: added. 0: it was there already. -1: the table is full, or the flash did not take it.
  int add(const char *name) {
    if (loading < 0 || adding >= room()) return -1;
    uint32_t at, fp;
    spot(name, at, fp);
    const uint32_t base = (uint32_t)loading * half + SECTOR;
    for (uint32_t tries = 0; tries < slots; tries++) {
      const uint32_t v = hw.look(base + at * 4);
      if (v == fp) return 0;
      if (v == EMPTY) {
        if (!hw.put(base + at * 4, fp)) return -1;
        adding++;
        return 1;
      }
      if (++at == slots) at = 0;
    }
    return -1;
  }
  // The new list takes over. `when` is the time it was loaded, in seconds since 1970, or 0 when the board has no clock.
  bool finishLoad(uint32_t when) {
    if (loading < 0) return false;
    const uint32_t h = (uint32_t)loading * half, s = turn + 1;
    bool ok = adding > 0 && hw.put(h + 4, s) && hw.put(h + 8, adding) && hw.put(h + 12, when) && hw.put(h + 16, slots) &&
              hw.put(h + 20, ~(MAGIC ^ s ^ adding ^ when ^ slots)) && hw.put(h, MAGIC);      // the first word goes in last
    uint32_t a, b, c;
    ok = ok && header(loading, a, b, c);
    if (ok) { live = loading; turn = s; names = adding; made = when; }
    loading = -1;
    return ok;
  }
  void stopLoad() { loading = -1; }

  bool has(const char *name) const {
    if (live < 0) return false;
    uint32_t at, fp;
    spot(name, at, fp);
    const uint32_t base = (uint32_t)live * half + SECTOR;
    for (uint32_t tries = 0; tries < slots; tries++) {
      const uint32_t v = hw.look(base + at * 4);
      if (v == fp) return true;
      if (v == EMPTY) return false;
      if (++at == slots) at = 0;
    }
    return false;
  }

 private:
  void spot(const char *name, uint32_t &at, uint32_t &fp) const {
    const uint64_t m = mark(name);
    at = (uint32_t)(m >> 32) % slots;              // where it sits comes from one half of the mark,
    fp = (uint32_t)m;                              // and what is written there from the other half
    if (fp == EMPTY) fp = 0xFFFFFFFE;
  }
  bool header(int k, uint32_t &s, uint32_t &c, uint32_t &w) const {
    const uint32_t h = (uint32_t)k * half;
    if (hw.look(h) != MAGIC) return false;
    s = hw.look(h + 4); c = hw.look(h + 8); w = hw.look(h + 12);
    return hw.look(h + 16) == slots && hw.look(h + 20) == ~(MAGIC ^ s ^ c ^ w ^ slots) && c > 0 && c <= slots;
  }
  Hw &hw;
  uint32_t half = 0, slots = 0, names = 0, made = 0, turn = 0, adding = 0;
  int live = -1, loading = -1;
};

// ---------------------------------------------------------------- the decision

// The names that get "there is no such name". Browsers and phones ask for them to find out
// whether they may go round the DNS server of this network.
static const char ASK_FIRST[] = "use-application-dns.net\nmask.icloud.com\nmask-h2.icloud.com";

template <class Big>
inline uint8_t decide(const char *name, const char *allowed, const char *stopped, const char *shortList, const Big &big, bool paused, bool askFirst) {
  if (!*name) return PASSED;
  if (askFirst && underAny(name, ASK_FIRST)) return NO_SUCH_NAME;
  if (paused) return PASSED;
  if (underAny(name, allowed)) return ALLOWED_BY_YOU;
  if (underAny(name, stopped)) return STOPPED_BY_YOU;
  if (underAny(name, shortList)) return STOPPED_SHORT;
  if (big.has(name)) return STOPPED_BIG;
  return PASSED;
}

// ---------------------------------------------------------------- questions that were passed on

struct Waiting {
  bool used = false;
  uint16_t theirs = 0, ours = 0, port = 0;
  uint32_t ip = 0, at = 0;
  uint8_t via = 0;
  bool plain = true;                   // a question we could read. Only those count against a service that stays silent
};

// Who asked what. Each question goes out under a new number, and the answer with that number goes back to the asker.
template <int N = 48> class Pending {
 public:
  bool inUse(uint16_t ours) const {
    for (int i = 0; i < N; i++)
      if (w[i].used && w[i].ours == ours) return true;
    return false;
  }
  // False when the number is in use. When there is no room, the oldest one makes way.
  bool add(uint32_t ip, uint16_t port, uint16_t theirs, uint16_t ours, uint8_t via, uint32_t now, bool plain = true) {
    if (inUse(ours)) return false;
    int at = -1;
    for (int i = 0; i < N && at < 0; i++)
      if (!w[i].used) at = i;
    if (at < 0) {
      at = 0;
      for (int i = 1; i < N; i++)
        if ((uint32_t)(now - w[i].at) > (uint32_t)(now - w[at].at)) at = i;
      dropped++;
    }
    w[at].used = true; w[at].ip = ip; w[at].port = port; w[at].theirs = theirs; w[at].ours = ours; w[at].via = via; w[at].at = now; w[at].plain = plain;
    return true;
  }
  // An answer came from service `via` under number `ours`. True when somebody waits for exactly that.
  bool take(uint16_t ours, uint8_t via, Waiting &out) {
    for (int i = 0; i < N; i++)
      if (w[i].used && w[i].ours == ours && w[i].via == via) { out = w[i]; w[i].used = false; return true; }
    return false;
  }
  // Forgets questions older than `afterMs` and tells `lost` which service did not answer.
  // A packet we could not read does not count: no service answers rubbish.
  template <class F> int expire(uint32_t now, uint32_t afterMs, F lost) {
    int n = 0;
    for (int i = 0; i < N; i++)
      if (w[i].used && (uint32_t)(now - w[i].at) >= afterMs) {
        w[i].used = false;
        if (w[i].plain) lost(w[i].via);
        n++;
      }
    return n;
  }
  int waiting() const {
    int n = 0;
    for (int i = 0; i < N; i++) n += w[i].used ? 1 : 0;
    return n;
  }
  uint32_t dropped = 0;

 private:
  Waiting w[N];
};

// Which of the two DNS services gets the next question. After three in a row with no answer, it is the other one's turn.
struct Choice {
  uint8_t now = 0, silent = 0;
  void answered(uint8_t via) { if (via == now) silent = 0; }
  void lost(uint8_t via) {
    if (via == now && ++silent >= 3) { now ^= 1; silent = 0; }
  }
};

// ---------------------------------------------------------------- what the page shows

struct Counts {
  uint32_t asked = 0, stopped = 0, hour = 0;
  uint16_t hourAsked[24] = {0}, hourStopped[24] = {0};
  // `upHour` is the number of full hours the board has run.
  void roll(uint32_t upHour) {
    if (upHour - hour > 24) hour = upHour - 24;
    while (hour < upHour) { hour++; hourAsked[hour % 24] = 0; hourStopped[hour % 24] = 0; }
  }
  void note(bool stoppedIt) {
    asked++;
    if (hourAsked[hour % 24] < 65535) hourAsked[hour % 24]++;
    if (!stoppedIt) return;
    stopped++;
    if (hourStopped[hour % 24] < 65535) hourStopped[hour % 24]++;
  }
  // i = 0 is 23 hours ago, i = 23 is this hour.
  uint16_t askedIn(int i) const { return hourAsked[(hour + 1 + i) % 24]; }
  uint16_t stoppedIn(int i) const { return hourStopped[(hour + 1 + i) % 24]; }
  uint32_t dayAsked() const { uint32_t n = 0; for (int i = 0; i < 24; i++) n += hourAsked[i]; return n; }
  uint32_t dayStopped() const { uint32_t n = 0; for (int i = 0; i < 24; i++) n += hourStopped[i]; return n; }
};

// The last names, newest first. Only names: not which device asked.
template <int N = 30, int W = 80> class Recent {
 public:
  void add(const char *n, uint8_t why) {
    for (int i = 0; i < have && i < 6; i++)        // a browser asks three times for one name: once is enough here
      if (strncmp(name[(next - 1 - i + 2 * N) % N], n, W - 1) == 0) return;
    strncpy(name[next], n, W - 1);
    name[next][W - 1] = 0;
    reason[next] = why;
    whole[next] = strlen(n) < (size_t)W;
    next = (next + 1) % N;
    if (have < N) have++;
  }
  int size() const { return have; }
  const char *at(int i) const { return name[(next - 1 - i + 2 * N) % N]; }       // 0 is the newest
  uint8_t why(int i) const { return reason[(next - 1 - i + 2 * N) % N]; }
  bool complete(int i) const { return whole[(next - 1 - i + 2 * N) % N]; }
  void clear() { have = 0; next = 0; }

 private:
  char name[N][W];
  uint8_t reason[N];
  bool whole[N];
  int next = 0, have = 0;
};

// ---------------------------------------------------------------- the whole job

// Takes each packet and says where it goes. The board and the program for the computer both run this, with their own Net.
// Net gives:  void toDevice(uint32_t ip, uint16_t port, const uint8_t *data, int len)
//             void toService(uint8_t via, const uint8_t *data, int len)      via is 0 or 1: the two DNS services
//             uint16_t random16()
template <class Net, class Big, int N = 48> class Server {
 public:
  Server(Net &n, const Big &b) : net(n), big(b) {}

  const char *allowed = "", *stopped = "", *shortList = "";
  bool paused = false, askFirst = true, keepNames = true;
  Counts counts;
  Recent<> lastStopped, lastPassed;
  Choice choice;
  Pending<N> pending;
  uint32_t unanswered = 0, unread = 0;

  // A packet from a device in the home. `p` may be changed.
  void fromDevice(uint8_t *p, int n, uint32_t ip, uint16_t port, uint32_t now) {
    if (n < 12 || n > MAX_PACKET || (p[2] & 0x80)) return;       // too short, too long, or an answer: not for us
    Question q;
    const bool plain = readQuestion(p, n, q);
    if (plain) {
      const uint8_t why = decide(q.name, allowed, stopped, shortList, big, paused, askFirst);
      counts.note(stops(why));
      if (keepNames && q.name[0]) (stops(why) ? lastStopped : lastPassed).add(q.name, why);
      if (stops(why)) {
        const int len = stopReply(p, q, why == NO_SUCH_NAME, reply, sizeof reply);
        if (len) net.toDevice(ip, port, reply, len);
        return;
      }
    } else {
      unread++;
    }
    if (plain) fitAnswer(p, n, q);
    uint16_t ours = net.random16();                              // it goes out under a number of our own
    for (int tries = 0; tries < 8 && pending.inUse(ours); tries++) ours = net.random16();
    const uint16_t theirs = (uint16_t)(p[0] << 8 | p[1]);
    if (!pending.add(ip, port, theirs, ours, choice.now, now, plain)) return;
    p[0] = (uint8_t)(ours >> 8);
    p[1] = (uint8_t)ours;
    net.toService(choice.now, p, n);
  }

  // A packet from DNS service `via`. `p` may be changed. Only an answer that somebody waits for is passed back.
  void fromService(uint8_t *p, int n, uint8_t via) {
    if (n < 12 || n > MAX_PACKET || !(p[2] & 0x80)) return;
    Waiting w;
    if (!pending.take((uint16_t)(p[0] << 8 | p[1]), via, w)) return;
    choice.answered(via);
    p[0] = (uint8_t)(w.theirs >> 8);
    p[1] = (uint8_t)w.theirs;
    net.toDevice(w.ip, w.port, p, n);
  }

  // Call a few times a second. Questions with no answer after four seconds are forgotten; the device asks again by itself.
  void tick(uint32_t now) {
    unanswered += (uint32_t)pending.expire(now, 4000, [this](uint8_t via) { choice.lost(via); });
  }

 private:
  Net &net;
  const Big &big;
  uint8_t reply[MAX_PACKET + 32];
};

inline const char *whyText(uint8_t why) {
  switch (why) {
    case ALLOWED_BY_YOU: return "Passed: it is on your list of allowed names.";
    case STOPPED_BY_YOU: return "Stopped: it is on your own list.";
    case STOPPED_SHORT: return "Stopped: it is on the short list in the program.";
    case STOPPED_BIG: return "Stopped: it is on the big list.";
    case NO_SUCH_NAME: return "Answered \"no such name\". Browsers ask for this name to learn that they must use this DNS server.";
    default: return "Passed: it is on no list.";
  }
}

}  // namespace adstop
