// How fast did a file come in, and is that slow for this line?
// No Arduino code in here, so the same file runs in the test on a computer.
//
// A test opens a few connections at once and asks for a piece of a file on each. The speed is
// measured only while all of them deliver: from the moment the last one starts, until the first
// one is done. Every test is written down with its time, and the middle speed of the last week
// is "the usual". A test far below the usual is "slow".
#pragma once
#include <stdint.h>
#include <string.h>

namespace speedlog {

const uint32_t REAL_TIME = 1700000000;   // any clock before November 2023 is not set yet
const int MAX_TESTS = 336;               // a week at one test every 30 minutes. The oldest is dropped
const int MAX_STREAMS = 6;               // connections at once
const int MIN_FOR_USUAL = 8;             // good tests needed before anything is called usual, or slow
const uint32_t WEEK = 7 * 86400;
const uint32_t WINDOW = 5760;            // bytes this board takes in on one connection before the far side has to wait for its answer

enum What : uint8_t { GOOD = 0, NO_WIFI = 1, NO_ANSWER = 2, NOT_A_FILE = 3, CUT_OFF = 4 };

// One test. `speed` counts in steps of 10 kbit/s, so 1240 is 12.4 Mbit/s. `ms` is how long the
// test server took to answer the first knock, 255 for "255 or more".
struct Test { uint32_t at; uint16_t speed; uint8_t ms; uint8_t what; };

inline uint16_t toSpeed(uint32_t bytes, uint32_t ms) {
  if (!ms) return 0;
  const uint64_t v = ((uint64_t)bytes * 8 + (uint64_t)ms * 5) / ((uint64_t)ms * 10);
  return v > 65535 ? 65535 : v < 1 ? 1 : (uint16_t)v;
}

// The most this board can measure to a server that answers in `ms`. One connection carries one
// WINDOW of bytes for each trip there and back, and no more. Worked out, not measured.
inline uint16_t limit(uint8_t ms, int streams) {
  const uint32_t v = (uint32_t)streams * WINDOW * 8 / ((uint32_t)(ms ? ms : 1) * 10);
  return v > 65535 ? 65535 : (uint16_t)v;
}
// True when a test came this close to the limit: then the line is that fast, or faster.
inline bool atLimit(const Test &t, int streams) {
  return t.what == GOOD && (uint32_t)t.speed * 100 >= (uint32_t)limit(t.ms, streams) * 80;
}

// ---- the lines a web server sends in front of the file ----------------------------------------
struct Head {
  static const int MAX_HEAD = 2048;
  bool done = false;
  int status = 0;              // 200, 206, 404 ... 0 when the first line is not from a web server

  // Give it the bytes as they come. It returns how many of them belong to the head.
  // The rest of that chunk is the file.
  int feed(const uint8_t *p, int n) {
    int i = 0;
    for (; i < n && !done && seen < MAX_HEAD; i++) {
      const char c = (char)p[i];
      if (seen < (int)sizeof first) first[seen] = c;
      seen++;
      if (c == '\n') {
        if (emptyLine) { done = true; readStatus(); }
        emptyLine = true;
      } else if (c != '\r') {
        emptyLine = false;
      }
    }
    return i;
  }
  bool file() const { return done && (status == 200 || status == 206); }
  // True when it is clear that no file will come: a wrong answer, or a head with no end.
  bool hopeless() const { return (done && !file()) || (!done && seen >= MAX_HEAD); }

 private:
  void readStatus() {
    status = 0;
    if (seen < 12 || memcmp(first, "HTTP/1.", 7) != 0 || first[8] != ' ') return;
    for (int k = 9; k < 12; k++) {
      if (first[k] < '0' || first[k] > '9') { status = 0; return; }
      status = status * 10 + (first[k] - '0');
    }
  }
  char first[12] = {0};
  int seen = 0;
  bool emptyLine = false;
};

// ---- the stopwatch of one test ----------------------------------------------------------------
struct Meter {
  uint32_t maxMs = 10000;      // a test never reads for longer than this
  uint32_t stallMs = 4000;     // nothing at all for this long: the line is gone, stop
  uint32_t minMs = 100;        // a shorter measure is not trusted
  uint32_t minBytes = 16000;   // and neither is a smaller one

  void begin(int streams, uint32_t now) {
    n = streams < 1 ? 1 : streams > MAX_STREAMS ? MAX_STREAMS : streams;
    for (int i = 0; i < MAX_STREAMS; i++) { each[i] = 0; started[i] = over[i] = false; }
    nStarted = 0;
    open = closed = false;
    t0 = t1 = counted = total = 0;
    startAt = lastAt = now;
  }
  // `bytes` of the file arrived on one connection.
  void got(int stream, uint32_t bytes, uint32_t now) {
    if (stream < 0 || stream >= n || !bytes) return;
    each[stream] += bytes;
    total += bytes;
    lastAt = now;
    if (closed) return;
    if (!started[stream]) {
      started[stream] = true;
      if (++nStarted == n) { open = true; t0 = t1 = now; return; }   // these bytes were on their way before the measure began
    }
    if (open) { counted += bytes; t1 = now; }
  }
  // One connection has delivered all it was asked for, or was closed by the far side.
  void end(int stream) {
    if (stream < 0 || stream >= n || over[stream]) return;
    over[stream] = true;
    closed = true;
  }
  bool stalled(uint32_t now) const { return !closed && now - lastAt >= stallMs; }
  bool done(uint32_t now) const { return closed || now - startAt >= maxMs || stalled(now); }
  uint32_t of(int stream) const { return stream >= 0 && stream < n ? each[stream] : 0; }
  uint32_t all() const { return total; }           // every byte of the file, measured or not
  uint32_t measuredMs() const { return open ? t1 - t0 : 0; }

  // What to write down. `ms` is the answer time of the server.
  Test result(uint8_t ms, uint32_t now) const {
    Test t = {0, 0, ms, CUT_OFF};
    if (stalled(now) || !open) return t;
    const uint32_t span = t1 - t0;
    if (span < minMs || counted < minBytes) return t;
    t.speed = toSpeed(counted, span);
    t.what = GOOD;
    return t;
  }

 private:
  int n = 1, nStarted = 0;
  uint32_t each[MAX_STREAMS];
  bool started[MAX_STREAMS], over[MAX_STREAMS];
  bool open = false, closed = false;
  uint32_t t0 = 0, t1 = 0, counted = 0, total = 0, startAt = 0, lastAt = 0;
};

// ---- when the next test is --------------------------------------------------------------------
struct Plan {
  uint32_t every = 1800;       // seconds between two tests
  uint32_t firstAfter = 20;    // seconds after the Wi-Fi works for the first time
  uint32_t bytes = 1000000;    // how much one test downloads at most
  int streams = 4;

  void fix() {
    if (every < 120) every = 120;
    if (every > 86400) every = 86400;
    if (bytes < 100000) bytes = 100000;
    if (bytes > 4000000) bytes = 4000000;
    if (streams < 1) streams = 1;
    if (streams > MAX_STREAMS) streams = MAX_STREAMS;
  }
  uint32_t each() const { return bytes / (uint32_t)streams; }                              // bytes asked for on one connection
  uint32_t aDay() const { return (uint32_t)((uint64_t)bytes * (86400 / every) / 1000); }   // kilobytes a day, at most

  // Call it once a second with the board's stopwatch. True: run a test now.
  bool due(uint32_t up, bool joinedOnce) {
    if (!joinedOnce) return false;
    if (!begun) { begun = true; at = up + firstAfter; return false; }
    if ((int32_t)(up - at) < 0) return false;
    at += every;
    if ((int32_t)(up - at) >= 0) at = up + every;      // the board was held up: no two tests in a row
    return true;
  }
  void soon(uint32_t up) { begun = true; at = up; }    // someone asked for a test now
  uint32_t wait(uint32_t up) const { return begun && (int32_t)(at - up) > 0 ? at - up : 0; }

 private:
  bool begun = false;
  uint32_t at = 0;
};

// ---- every test of the last week --------------------------------------------------------------
struct Summary { uint16_t tests, good, failed, slow, best, worst, middle; };

struct Log {
  Test list[MAX_TESTS];
  int count = 0;

  // `up` is the board's stopwatch, `now` the clock time, or 0 when the board does not know it yet.
  void add(Test t, uint32_t up, uint32_t now) {
    t.at = now >= REAL_TIME ? now : up;
    if (count == MAX_TESTS) { memmove(list, list + 1, sizeof(Test) * (MAX_TESTS - 1)); count--; }
    list[count++] = t;
  }
  // The board has learned the time. Tests that carry stopwatch time get clock time.
  int clockKnown(uint32_t up, uint32_t now) {
    if (now < REAL_TIME) return 0;
    int fixed = 0;
    for (int i = 0; i < count; i++)
      if (list[i].at < REAL_TIME) { list[i].at = now - (up - list[i].at); fixed++; }
    return fixed;
  }
  // Fills the list from saved bytes. Anything that does not look like a list is ignored.
  // A test with stopwatch time from before a restart cannot be placed any more, and is dropped.
  void load(const void *bytes, size_t length) {
    count = 0;
    if (!bytes || length % sizeof(Test) || length > sizeof list) return;
    const int n = (int)(length / sizeof(Test));
    for (int i = 0; i < n; i++) {
      Test t;
      memcpy(&t, (const uint8_t *)bytes + (size_t)i * sizeof(Test), sizeof t);
      if (t.what > CUT_OFF || (t.what == GOOD) != (t.speed > 0)) { count = 0; return; }
      if (t.at >= REAL_TIME) list[count++] = t;
    }
  }
  size_t bytes() const { return (size_t)count * sizeof(Test); }

  // The middle speed of the good tests of the last week before the newest one. 0: too few so far.
  uint16_t usual() const { return count ? middle(list[count - 1].at >= WEEK ? list[count - 1].at - WEEK : 0, nullptr) : 0; }
  // Slow: a good test below `percent` of the usual.
  static bool slow(const Test &t, uint16_t usualSpeed, int percent) {
    return t.what == GOOD && usualSpeed && (uint32_t)t.speed * 100 < (uint32_t)usualSpeed * (uint32_t)percent;
  }
  // The tests from `from` on.
  Summary since(uint32_t from, int percent) const {
    Summary s = {0, 0, 0, 0, 0, 0, 0};
    const uint16_t u = usual();
    for (int i = 0; i < count; i++) {
      const Test &t = list[i];
      if (t.at < from) continue;
      s.tests++;
      if (t.what != GOOD) { s.failed++; continue; }
      if (!s.good || t.speed > s.best) s.best = t.speed;
      if (!s.good || t.speed < s.worst) s.worst = t.speed;
      s.good++;
      if (slow(t, u, percent)) s.slow++;
    }
    int n = 0;
    s.middle = middle(from, &n);
    if (n < 1) s.middle = 0;
    return s;
  }

 private:
  // The middle of the good speeds from `from` on. With `howMany` it answers for any number of
  // tests, without it only from MIN_FOR_USUAL on.
  uint16_t middle(uint32_t from, int *howMany) const {
    static uint16_t v[MAX_TESTS];
    int n = 0;
    for (int i = 0; i < count; i++) {
      if (list[i].what != GOOD || list[i].at < from) continue;
      int k = n++;
      for (; k > 0 && v[k - 1] > list[i].speed; k--) v[k] = v[k - 1];
      v[k] = list[i].speed;
    }
    if (howMany) *howMany = n;
    if (n == 0 || (!howMany && n < MIN_FOR_USUAL)) return 0;
    return n % 2 ? v[n / 2] : (uint16_t)(((uint32_t)v[n / 2 - 1] + v[n / 2]) / 2);
  }
};

// What the page says about one test.
enum Mark { PLAIN = 0, SLOW = 1, AT_LIMIT = 2, FAILED = 3 };
inline Mark mark(const Test &t, uint16_t usualSpeed, int percent, int streams) {
  if (t.what != GOOD) return FAILED;
  if (Log::slow(t, usualSpeed, percent)) return SLOW;     // slow comes first: a server that answers late makes the limit small
  return atLimit(t, streams) ? AT_LIMIT : PLAIN;
}

}  // namespace speedlog
