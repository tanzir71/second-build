// Checks the rules of Mute Key on a computer.
//   g++ -std=c++17 test_mute.cpp -o test_mute && ./test_mute
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../firmware/mute_key/mute_logic.h"

using namespace mutekey;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

static std::string text(const Shortcut& s) {
  char b[64];
  Text t(b, sizeof b);
  format(s, t);
  return b;
}
static bool reads(const char* in, Shortcut& s) {
  const char* why = nullptr;
  return parse(in, s, why);
}
static std::string spelled(const char* in) {       // what the board makes of a shortcut somebody typed
  Shortcut s;
  const char* why = nullptr;
  return parse(in, s, why) ? text(s) : std::string("error: ") + why;
}
static std::string say(Settings& s, const char* line, bool* changed = nullptr) {
  static char b[REPLY_ROOM];
  Text t(b, sizeof b);
  bool c = command(line, s, t, "0.1");
  if (changed) *changed = c;
  return b;
}
static bool endsReady(const std::string& r) { return r.size() >= 6 && r.compare(r.size() - 6, 6, "ready\n") == 0; }

// ---------------------------------------------------------------- a pretend hand, board and computer
struct Sent {
  uint64_t at;
  uint8_t kind, mods;
  uint16_t use;        // 0 and no mods: everything let go
};
struct Seen {
  uint64_t at;
  Event what;
};
struct Bench {
  MuteKey k;
  uint64_t now = 4294960000ULL;        // milliseconds, close to where 32 bits run round, on purpose
  uint32_t seed = 99;
  uint32_t stepMs = 5;                 // the board looks at the button this often
  bool bounce = false, awake = true;
  int busyOneIn = 0;                   // the USB side is busy now and then
  bool hand = false;
  uint64_t bounceUntil = 0;
  std::vector<Sent> sent;
  std::vector<Seen> seen;
  int badReports = 0;

  Bench() { k.set.defaults(); k.apply(); }
  uint32_t rnd(uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; }
  void take(const uint8_t* r, uint8_t n) {
    if (r[0] == KEY_REPORT && n == KEY_BYTES) {
      if (r[2] || r[4] || r[5] || r[6] || r[7] || r[8]) badReports++;
      sent.push_back({now, KEY, r[1], r[3]});
    } else if (r[0] == MEDIA_REPORT && n == MEDIA_BYTES) sent.push_back({now, MEDIA, 0, (uint16_t)(r[1] | (r[2] << 8))});
    else badReports++;
  }
  void run(uint64_t ms) {
    const uint64_t end = now + ms;
    while (now < end) {
      bool raw = hand;
      if (bounce && now < bounceUntil) raw = rnd(2) == 1;
      Event e = k.tick(raw, (uint32_t)now);
      if (e != NO_EVENT) seen.push_back({now, e});
      uint8_t r[REPORT_MAX];
      bool isDown = false;
      uint8_t n = k.line.due((uint32_t)now, r, isDown);
      if (n && awake && !(busyOneIn && rnd((uint32_t)busyOneIn) == 0)) { take(r, n); k.line.sent((uint32_t)now); }
      now += stepMs;
    }
  }
  void put(bool down) { hand = down; bounceUntil = now + 1 + rnd(8); }
  void press(uint64_t ms) { put(true); run(ms); put(false); }
  int count(Event e) const { int n = 0; for (const Seen& s : seen) n += s.what == e; return n; }
  int downs() const { int n = 0; for (const Sent& s : sent) n += (s.mods || s.use); return n; }
  // Every "down" is followed by an "up" of the same kind before anything else, and nothing is down at the end.
  bool tidy() const {
    bool isDown = false;
    uint8_t kind = 0;
    for (const Sent& s : sent) {
      bool d = s.mods || s.use;
      if (d && isDown) return false;
      if (!d && isDown && s.kind != kind) return false;
      if (d) kind = s.kind;
      isDown = d;
    }
    return !isDown;
  }
};

// What the hand did, worked out a second way, to compare with.
struct Push {
  uint32_t down, gap;      // how long the button was down, and how long it was up after that
};
static std::vector<Event> expected(const std::vector<Push>& p, bool useTwo, bool useHeld, uint32_t longMs, uint32_t gapMs) {
  std::vector<Event> e;
  for (size_t i = 0; i < p.size();) {
    if (useHeld && p[i].down >= longMs) { e.push_back(HELD_START); e.push_back(HELD_END); i++; continue; }
    if (useTwo && i + 1 < p.size() && p[i].gap < gapMs) { e.push_back(TWO); i += 2; continue; }
    e.push_back(ONE);
    i++;
  }
  return e;
}

// Reads a report description the way a computer does, far enough to add up the bits of each report.
struct Described {
  int bits[4] = {0, 0, 0, 0};
  int depth = 0, opened = 0;
  bool fine = true;
  uint32_t page[4] = {0, 0, 0, 0}, usageMax[4] = {0, 0, 0, 0}, logicalMax[4] = {0, 0, 0, 0};
};
static Described describe(const uint8_t* d, size_t n) {
  Described out;
  uint32_t size = 0, count = 0, id = 0, page = 0, uMax = 0, lMax = 0;
  for (size_t i = 0; i < n;) {
    uint8_t head = d[i], len = head & 3;
    if (len == 3) len = 4;
    if (i + 1 + len > n) { out.fine = false; break; }
    uint32_t v = 0;
    for (uint8_t k = 0; k < len; k++) v |= (uint32_t)d[i + 1 + k] << (8 * k);
    switch (head & 0xFC) {
      case 0x04: page = v; break;
      case 0x74: size = v; break;
      case 0x94: count = v; break;
      case 0x84: id = v; if (id > 3) out.fine = false; break;
      case 0x28: uMax = v; break;
      case 0x24: lMax = v; break;
      case 0xA0: out.depth++; out.opened++; break;
      case 0xC0: out.depth--; if (out.depth < 0) out.fine = false; break;
      case 0x80:
        if (id > 3) break;
        out.bits[id] += (int)(size * count);
        if (!(v & 1)) { out.page[id] = page; out.usageMax[id] = uMax; out.logicalMax[id] = lMax; }   // the last field that carries data
        break;
      default: break;
    }
    i += 1 + len;
  }
  if (out.depth != 0) out.fine = false;
  return out;
}

int main() {
  // ---------------------------------------------------------------- what the computer is told
  {
    Described d = describe(REPORT_DESC, sizeof REPORT_DESC);
    CHECK(d.fine);
    CHECK(d.opened == 2);
    CHECK(d.bits[0] == 0);                           // every report has a number
    CHECK(d.bits[KEY_REPORT] == 8 * (KEY_BYTES - 1));
    CHECK(d.bits[MEDIA_REPORT] == 8 * (MEDIA_BYTES - 1));
    CHECK(d.page[KEY_REPORT] == 0x07 && d.usageMax[KEY_REPORT] >= 0x73 && d.logicalMax[KEY_REPORT] >= 0x73);   // f24 fits
    CHECK(d.page[MEDIA_REPORT] == 0x0C);
    for (const Named& m : MEDIAS) CHECK(m.use <= d.usageMax[MEDIA_REPORT] && m.use <= d.logicalMax[MEDIA_REPORT]);
    CHECK(KEY_BYTES <= REPORT_MAX && MEDIA_BYTES <= REPORT_MAX);
  }

  // ---------------------------------------------------------------- shortcuts as text
  {
    Shortcut s;
    CHECK(reads("alt+a", s) && s.kind == KEY && s.mods == 0x04 && s.use == 0x04 && !s.hold);
    CHECK(reads("ctrl+shift+m", s) && s.mods == 0x03 && s.use == 0x10);
    CHECK(reads("ctrl+d", s) && s.mods == 0x01 && s.use == 0x07);
    CHECK(reads("ctrl+e", s) && s.use == 0x08);
    CHECK(reads("alt+v", s) && s.use == 0x19);
    CHECK(reads("ctrl+shift+o", s) && s.use == 0x12);
    CHECK(reads("win+alt+k", s) && s.mods == 0x0C && s.use == 0x0E);
    CHECK(reads("space", s) && s.mods == 0 && s.use == 0x2C);
    CHECK(reads("z", s) && s.use == 0x1D);
    CHECK(reads("1", s) && s.use == 0x1E);
    CHECK(reads("9", s) && s.use == 0x26);
    CHECK(reads("0", s) && s.use == 0x27);
    CHECK(reads("f1", s) && s.use == 0x3A);
    CHECK(reads("f12", s) && s.use == 0x45);
    CHECK(reads("f13", s) && s.use == 0x68);
    CHECK(reads("f24", s) && s.use == 0x73);
    CHECK(reads("enter", s) && s.use == 0x28);
    CHECK(reads("esc", s) && s.use == 0x29);
    CHECK(reads("up", s) && s.use == 0x52);
    CHECK(reads("mute", s) && s.kind == MEDIA && s.use == 0xE2 && s.mods == 0);
    CHECK(reads("volup", s) && s.use == 0xE9);
    CHECK(reads("voldown", s) && s.use == 0xEA);
    CHECK(reads("play", s) && s.use == 0xCD);
    CHECK(reads("next", s) && s.use == 0xB5);
    CHECK(reads("prev", s) && s.use == 0xB6);
    CHECK(reads("nothing", s) && s.kind == NOTHING);
    CHECK(reads("none", s) && s.kind == NOTHING);
    CHECK(reads("hold space", s) && s.hold && s.use == 0x2C);
    CHECK(reads("hold ctrl+space", s) && s.hold && s.mods == 0x01);
    CHECK(reads("rctrl", s) && s.kind == KEY && s.mods == 0x10 && s.use == 0);       // a modifier key alone
    CHECK(reads("ctrl+shift", s) && s.mods == 0x03 && s.use == 0);

    // other names for the same keys, capitals and spaces
    CHECK(spelled("cmd+shift+a") == "win+shift+a");
    CHECK(spelled("Command+D") == "win+d");
    CHECK(spelled("option+space") == "alt+space");
    CHECK(spelled("Opt + Space") == "alt+space");
    CHECK(spelled("control+e") == "ctrl+e");
    CHECK(spelled("super+l") == "win+l");
    CHECK(spelled("altgr+q") == "ralt+q");
    CHECK(spelled("  CTRL + SHIFT + M  ") == "ctrl+shift+m");
    CHECK(spelled("m+shift+ctrl") == "ctrl+shift+m");                               // any order in, one order out
    CHECK(spelled("ctrl+ctrl+m") == "ctrl+m");
    CHECK(spelled("escape") == "esc" && spelled("return") == "enter" && spelled("del") == "delete");
    CHECK(spelled("F5") == "f5" && spelled("HOLD F15") == "hold f15");
    CHECK(spelled("NOTHING") == "nothing");

    // what is not a shortcut
    for (const char* bad : {"", "   ", "+", "ctrl+", "+a", "ctrl++a", "a+b", "ctrl+a+b", "mute+a", "ctrl+mute", "mute+ctrl", "play+next",
                            "f0", "f25", "f01", "f100", "fx", "ab", "ctr+a", "ctrl-a", "ctrl a", "nothing+a", "a+nothing", "ctrl+nothing",
                            "hold nothing", "hold", "hold ", "holdspace", "averyveryverylongword", "ctrl+averyveryverylongword", "é", "#", "10"}) {
      const char* why = nullptr;
      CHECK(!parse(bad, s, why) && why && strlen(why) > 10);
    }
    Shortcut keep;
    reads("alt+a", keep);
    const char* why = nullptr;
    CHECK(!parse("a+b", keep, why) && keep.use == 0x04 && keep.mods == 0x04);        // a mistake changes nothing

    // every key, with every mix of ctrl, shift, alt and win, left and right: text and back gives the same
    int wrong = 0, tried = 0;
    for (int use = 0; use <= 0x73; use++) {
      bool isKey = (use >= 0x04 && use <= 0x52) || (use >= 0x68 && use <= 0x73);
      for (int mods = 0; mods < 256; mods++) {
        Shortcut a, b;
        a.kind = KEY;
        a.mods = (uint8_t)mods;
        a.use = (uint16_t)use;
        bool hasName = use == 0 ? mods != 0 : text(a).find('?') == std::string::npos;
        if (!isKey && use != 0) { if (allowed(a, true)) wrong++; continue; }
        if (!hasName) { if (use != 0 && allowed(a, true)) { /* a key with no name: it can be kept, but nobody can type it */ } continue; }
        tried++;
        for (int hold = 0; hold < 2; hold++) {
          a.hold = hold == 1;
          if (!reads(text(a).c_str(), b) || !a.same(b) || !allowed(a, true) || allowed(a, false) != !a.hold) wrong++;
        }
      }
    }
    CHECK(wrong == 0);
    CHECK(tried > 15000);
    // every name in the tables is one the board can read and write back
    for (size_t i = 0; i < 23; i++) { Shortcut a; CHECK(reads(KEYS[i].name, a) && text(a) == KEYS[i].name); }
    for (const Named& m : MEDIAS) { Shortcut a; CHECK(reads(m.name, a) && a.kind == MEDIA && text(a) == m.name && allowed(a, false)); }
    for (const Named& m : MODS) { Shortcut a; CHECK(reads(m.name, a) && a.mods == m.use); }
    // no two names in the tables for one thing, among the names it answers with
    for (size_t i = 0; i < 23; i++) for (size_t j = i + 1; j < 23; j++) CHECK(KEYS[i].use != KEYS[j].use);
    printf("  shortcuts: %d spellings read back the same\n", tried * 2);
  }

  // ---------------------------------------------------------------- the ready-made sets
  {
    size_t n = sizeof PRESETS / sizeof PRESETS[0];
    CHECK(n == 10);
    for (size_t i = 0; i < n; i++) {
      Settings s;
      CHECK(s.use(PRESETS[i]));
      CHECK(allowed(s.one, false) && allowed(s.two, false) && allowed(s.held, true));
      CHECK(s.one.kind != NOTHING && s.two.kind != NOTHING);
      CHECK(!s.one.same(s.two));
      CHECK(text(s.one) == spelled(PRESETS[i].one) && text(s.held) == spelled(PRESETS[i].held));
      for (size_t j = i + 1; j < n; j++) CHECK(strcmp(PRESETS[i].name, PRESETS[j].name) != 0);
      CHECK(strlen(PRESETS[i].name) < 16 && !strchr(PRESETS[i].name, ' ') && !strchr(PRESETS[i].words, '|'));
    }
    Settings d;
    d.defaults();
    CHECK(text(d.one) == "alt+a" && text(d.two) == "alt+v" && text(d.held) == "hold space" && d.light == FLASH);
    Settings mac;
    mac.use(PRESETS[1]);
    CHECK(text(mac.one) == "win+shift+a");            // cmd on a Mac is the key a PC calls win
  }

  // ---------------------------------------------------------------- keeping the settings
  {
    uint8_t b[SAVED], c[SAVED];
    int roundTrips = 0;
    for (const Preset& p : PRESETS)
      for (uint8_t light = 0; light < 2; light++) {
        Settings s, t;
        s.use(p);
        s.light = light;
        pack(s, b);
        CHECK(unpack(b, t));
        CHECK(t.one.same(s.one) && t.two.same(s.two) && t.held.same(s.held) && t.light == s.light);
        pack(t, c);
        CHECK(memcmp(b, c, SAVED) == 0);
        roundTrips++;
      }
    CHECK(roundTrips == 20);
    Settings s, t;
    s.defaults();
    pack(s, b);
    int taken = 0;
    for (size_t bit = 0; bit < SAVED * 8; bit++) {     // one wrong bit anywhere, and the settings are not believed
      memcpy(c, b, SAVED);
      c[bit / 8] ^= (uint8_t)(1 << (bit % 8));
      taken += unpack(c, t);
    }
    CHECK(taken == 0);
    memset(c, 0xFF, SAVED);
    CHECK(!unpack(c, t));                               // a new board
    memset(c, 0x00, SAVED);
    CHECK(!unpack(c, t));
    // bytes with a right checksum that still say something the board would never write
    auto forged = [&](size_t at, uint8_t value) {
      memcpy(c, b, SAVED);
      c[at] = value;
      uint32_t crc = crc32(c, 20);
      for (int i = 0; i < 4; i++) c[20 + i] = (uint8_t)(crc >> (8 * i));
      Settings keep;
      keep.use(PRESETS[2]);
      Settings before = keep;
      bool ok = unpack(c, keep);
      return ok || !keep.one.same(before.one);          // true means it was taken, or it spoiled what was there
    };
    CHECK(!forged(4, 2));        // a later layout
    CHECK(!forged(5, 2));        // a light mode there is none of
    CHECK(!forged(6, 3));        // a kind there is none of
    CHECK(!forged(6, 2));        // a media key with alt in front
    CHECK(!forged(8, 0x60));     // a key outside the list
    CHECK(!forged(9, 0x01));
    CHECK(!forged(18, 2));
    CHECK(!forged(19, 1));
    CHECK(!forged(14, 0));       // the long press set to nothing, but "hold" still on
    CHECK(crc32((const uint8_t*)"123456789", 9) == 0xCBF43926u);   // the known answer for this checksum
  }

  // ---------------------------------------------------------------- the button
  {
    Bench b;                                            // two presses and a hold are both in use
    b.run(100);
    b.press(80);
    uint64_t lifted = b.now;
    b.run(1000);
    CHECK(b.seen.size() == 1 && b.seen[0].what == ONE);
    CHECK(b.seen[0].at - lifted >= 300 && b.seen[0].at - lifted <= 300 + 20 + 10);   // it waited for a second press, and no longer
    CHECK(b.downs() == 1 && b.sent.size() == 2 && b.tidy());
    CHECK(b.sent[0].kind == KEY && b.sent[0].mods == 0x04 && b.sent[0].use == 0x04);  // alt+a
    CHECK(b.sent[1].at - b.sent[0].at >= Line::TAP_MS && b.sent[1].at - b.sent[0].at <= Line::TAP_MS + 10);
    CHECK(b.k.remembered);
  }
  {
    Bench b;                                            // two quick presses
    b.run(100);
    b.press(70);
    b.run(120);
    uint64_t second = b.now;
    b.press(70);
    b.run(1000);
    CHECK(b.seen.size() == 1 && b.seen[0].what == TWO);
    CHECK(b.seen[0].at - second <= 20 + 10);            // at once, as the finger comes down again
    CHECK(b.downs() == 1 && b.sent[0].mods == 0x04 && b.sent[0].use == 0x19 && b.tidy());   // alt+v
    CHECK(!b.k.remembered);
  }
  {
    Bench b;                                            // two slow presses are two single presses
    b.run(100);
    b.press(70);
    b.run(600);
    b.press(70);
    b.run(1000);
    CHECK(b.seen.size() == 2 && b.count(ONE) == 2 && b.downs() == 2 && b.tidy() && !b.k.remembered);
  }
  {
    Bench b;                                            // a hold: the key stays down for as long as the finger does
    b.run(100);
    uint64_t start = b.now;
    b.press(2300);
    uint64_t lifted = b.now;
    b.run(1000);
    CHECK(b.seen.size() == 2 && b.seen[0].what == HELD_START && b.seen[1].what == HELD_END);
    CHECK(b.seen[0].at - start >= 500 && b.seen[0].at - start <= 500 + 20 + 10);
    CHECK(b.sent.size() == 2 && b.sent[0].use == 0x2C && b.sent[0].mods == 0 && b.tidy());   // space
    CHECK(b.sent[0].at - start <= 500 + 20 + 25);
    CHECK(b.sent[1].at >= lifted && b.sent[1].at - lifted <= 20 + 25);
    CHECK(!b.k.remembered && !b.k.holding);
  }
  {
    Bench b;                                            // a press, then a press that stays down: two presses, and no hold
    b.run(100);
    b.press(70);
    b.run(100);
    b.press(2000);
    b.run(1000);
    CHECK(b.seen.size() == 1 && b.seen[0].what == TWO && b.downs() == 1 && b.tidy());
  }
  {
    Bench b;                                            // three quick presses: two presses, then one
    b.run(100);
    for (int i = 0; i < 3; i++) { b.press(60); b.run(100); }
    b.run(1000);
    CHECK(b.seen.size() == 2 && b.seen[0].what == TWO && b.seen[1].what == ONE && b.tidy());
  }
  {
    Bench b;                                            // nothing set for two presses: one press acts as the finger lifts
    b.k.set.two = Shortcut();
    b.k.apply();
    b.run(100);
    b.press(90);
    uint64_t lifted = b.now;
    b.run(1000);
    CHECK(b.seen.size() == 1 && b.seen[0].what == ONE && b.seen[0].at - lifted <= 20 + 10);
    b.press(60); b.run(100); b.press(60); b.run(1000);  // and two quick presses are two single ones
    CHECK(b.count(ONE) == 3 && b.count(TWO) == 0 && b.tidy());
  }
  {
    Bench b;                                            // nothing set for two presses or for a hold: it acts as the finger comes down
    b.k.set.two = Shortcut();
    b.k.set.held = Shortcut();
    b.k.apply();
    b.run(100);
    uint64_t start = b.now;
    b.press(3000);
    b.run(1000);
    CHECK(b.seen.size() == 1 && b.seen[0].what == ONE && b.seen[0].at - start <= 20 + 10);
    CHECK(b.sent.size() == 2 && b.sent[1].at - start < 200 && b.tidy());      // the key does not stay down with the finger
  }
  {
    Bench b;                                            // nothing set for a hold: a long press is a single press
    b.k.set.held = Shortcut();
    b.k.apply();
    b.run(100);
    b.press(2500);
    b.run(1000);
    CHECK(b.seen.size() == 1 && b.seen[0].what == ONE && b.tidy());
  }
  {
    Bench b;                                            // a long press that taps a shortcut once, and does not hold it
    const char* why = nullptr;
    parse("win+l", b.k.set.held, why);
    b.k.apply();
    b.run(100);
    uint64_t start = b.now;
    b.press(4000);
    b.run(1000);
    CHECK(b.count(HELD_START) == 1 && b.sent.size() == 2 && b.sent[0].mods == 0x08 && b.sent[0].use == 0x0F);
    CHECK(b.sent[1].at - start < 700 && b.tidy());
  }
  {
    Bench b;                                            // a touch too short to be a press, and a let-go too short to be one
    b.run(100);
    b.hand = true; b.run(10); b.hand = false; b.run(500);
    CHECK(b.seen.empty() && b.sent.empty());
    b.hand = true; b.run(200); b.hand = false; b.run(10); b.hand = true; b.run(1500); b.hand = false; b.run(1000);
    CHECK(b.seen.size() == 2 && b.seen[0].what == HELD_START && b.seen[1].what == HELD_END && b.tidy());
  }
  {
    Bench b;                                            // the clock runs round in the middle of a hold
    b.now = 4294967296ULL - 900;
    b.press(2000);
    b.run(1000);
    CHECK(b.seen.size() == 2 && b.seen[0].what == HELD_START && b.seen[1].what == HELD_END && b.tidy());
    CHECK(b.sent[1].at > 4294967296ULL);
  }
  {
    // many hands, compared with the same thing worked out a second way: every mix of settings, a bouncing button,
    // a USB side that is busy now and then
    int runs = 0, wrongEvents = 0, untidy = 0, wrongKeys = 0, pushes = 0;
    for (int mix = 0; mix < 4; mix++)
      for (int bounce = 0; bounce < 2; bounce++)
        for (uint32_t seed = 1; seed <= 40; seed++) {
          Bench b;
          b.seed = seed * 7919u + (uint32_t)mix * 31u + (uint32_t)bounce;
          b.bounce = bounce == 1;
          b.busyOneIn = seed % 3 == 0 ? 3 : 0;
          bool useTwo = mix & 1, useHeld = mix & 2;
          if (!useTwo) b.k.set.two = Shortcut();
          if (!useHeld) b.k.set.held = Shortcut();
          b.k.apply();
          std::vector<Push> p;
          for (int i = 0; i < 30; i++) {
            uint32_t down = b.rnd(3) == 0 ? 700 + b.rnd(1500) : 50 + b.rnd(350);
            uint32_t gap = b.rnd(2) == 0 ? 60 + b.rnd(160) : 450 + b.rnd(900);
            p.push_back({down, gap});
          }
          p.back().gap = 2000;
          b.run(100);
          for (const Push& x : p) { b.press(x.down); b.run(x.gap); }
          pushes += (int)p.size();
          std::vector<Event> want = expected(p, useTwo, useHeld, 500, 300);
          bool same = want.size() == b.seen.size();
          for (size_t i = 0; same && i < want.size(); i++) same = want[i] == b.seen[i].what;
          if (!same) wrongEvents++;
          if (!b.tidy() || b.badReports) untidy++;
          // what reached the computer is what the events ask for, in the same order. Nothing was thrown away: the USB side was never busy for long
          int expectDowns = 0;
          for (Event e : want) expectDowns += e == ONE || e == TWO || e == HELD_START;
          if (b.downs() != expectDowns || b.k.line.dropped) wrongKeys++;
          size_t at = 0;
          for (Event e : want) {
            if (e == HELD_END) continue;
            const Shortcut& s = e == ONE ? b.k.set.one : e == TWO ? b.k.set.two : b.k.set.held;
            while (at < b.sent.size() && !(b.sent[at].mods || b.sent[at].use)) at++;
            if (at >= b.sent.size() || b.sent[at].kind != s.kind || b.sent[at].mods != s.mods || b.sent[at].use != s.use) { wrongKeys++; break; }
            at++;
          }
          runs++;
        }
    CHECK(runs == 320);
    CHECK(wrongEvents == 0);
    CHECK(untidy == 0);
    CHECK(wrongKeys == 0);
    printf("  the button: %d runs with %d presses, %d read wrong\n", runs, pushes, wrongEvents);
  }

  // ---------------------------------------------------------------- what goes to the computer
  {
    uint8_t r[REPORT_MAX];
    Shortcut s;
    reads("ctrl+shift+m", s);
    CHECK(downReport(s, r) == 9 && r[0] == 1 && r[1] == 0x03 && r[2] == 0 && r[3] == 0x10 && r[4] == 0 && r[8] == 0);
    CHECK(upReport(s.kind, r) == 9 && r[0] == 1 && r[1] == 0 && r[3] == 0);
    reads("mute", s);
    CHECK(downReport(s, r) == 3 && r[0] == 2 && r[1] == 0xE2 && r[2] == 0);
    CHECK(upReport(s.kind, r) == 3 && r[0] == 2 && r[1] == 0 && r[2] == 0);
    reads("rctrl", s);
    CHECK(downReport(s, r) == 9 && r[1] == 0x10 && r[3] == 0);
  }
  {
    Bench b;                                            // the computer sleeps: presses are not kept for later
    b.awake = false;
    b.run(100);
    for (int i = 0; i < 6; i++) { b.press(80); b.run(900); }
    CHECK(b.count(ONE) == 6 && b.sent.empty());
    b.run(1000);
    b.awake = true;
    b.run(3000);
    CHECK(b.sent.empty() && b.k.line.count == 0 && b.k.line.dropped == 6);
    b.press(80);                                        // and the next press works as always
    b.run(1000);
    CHECK(b.sent.size() == 2 && b.tidy());
  }
  {
    Bench b;                                            // the computer falls asleep while a key is held: the "up" still gets there
    b.run(100);
    b.put(true);
    b.run(1500);
    CHECK(b.sent.size() == 1 && b.k.holding);
    b.awake = false;
    b.run(500);
    b.put(false);
    b.run(60000);
    CHECK(b.sent.size() == 1 && b.k.line.count == 1);
    b.awake = true;
    b.run(100);
    CHECK(b.sent.size() == 2 && b.tidy());
  }
  {
    Line l;                                             // more presses than the line has room for
    Shortcut s;
    reads("alt+a", s);
    CHECK(l.tap(s, 0) && l.tap(s, 0) && l.tap(s, 0) && l.tap(s, 0));
    CHECK(!l.tap(s, 0) && !l.press(s, 0) && l.count == 8 && l.dropped == 2);
    uint8_t r[REPORT_MAX];
    bool isDown = false;
    uint32_t now = 0;
    int downs = 0, ups = 0;
    for (; now < 600; now++) {
      if (l.due(now, r, isDown)) { (isDown ? downs : ups)++; l.sent(now); }
    }
    CHECK(downs == 4 && ups == 4 && l.count == 0);
    Shortcut nothing;
    CHECK(l.tap(nothing, now) && l.press(nothing, now) && l.release(nothing, now) && l.count == 0);   // nothing set: nothing sent
    CHECK(l.press(s, now) && l.count == 1);
    CHECK(l.tap(s, now) && l.tap(s, now) && l.tap(s, now) && !l.tap(s, now) && l.count == 7);
    CHECK(l.release(s, now) && l.count == 8);           // the "up" of a held key always has its place
  }

  // ---------------------------------------------------------------- the words over the serial port
  {
    Settings s;
    s.defaults();
    bool changed = true;
    CHECK(say(s, "status", &changed) == "Mute Key 0.1\none: alt+a\ntwo: alt+v\nlong: hold space\nlight: flash\nready\n" && !changed);
    CHECK(say(s, "one ctrl+shift+m", &changed) == "ok one: ctrl+shift+m\nready\n" && changed);
    CHECK(say(s, "one ctrl+shift+m", &changed) == "ok one: ctrl+shift+m\nready\n" && !changed);      // the same again: nothing to save
    CHECK(say(s, "ONE Cmd + Shift + A", &changed) == "ok one: win+shift+a\nready\n" && changed);
    CHECK(say(s, "two nothing", &changed) == "ok two: nothing\nready\n" && changed && s.two.kind == NOTHING);
    CHECK(say(s, "long win+l", &changed) == "ok long: win+l\nready\n" && changed && !s.held.hold);
    CHECK(say(s, "long hold f15", &changed) == "ok long: hold f15\nready\n" && changed && s.held.hold);
    CHECK(say(s, "one hold space", &changed) == "error: Only the long press can hold a key down.\nready\n" && !changed);
    CHECK(say(s, "two hold space", &changed).rfind("error: ", 0) == 0 && !changed);
    CHECK(say(s, "one a+b", &changed).rfind("error: One key only", 0) == 0 && !changed && text(s.one) == "win+shift+a");
    CHECK(say(s, "one", &changed).rfind("error: Type a shortcut", 0) == 0 && !changed);
    CHECK(say(s, "one xyz", &changed).rfind("error: I do not know that key", 0) == 0 && !changed);
    CHECK(say(s, "light remember", &changed) == "ok light: remember\nready\n" && changed && s.light == REMEMBER);
    CHECK(say(s, "light remember", &changed) == "ok light: remember\nready\n" && !changed);
    CHECK(say(s, "light blue", &changed).rfind("error: ", 0) == 0 && !changed && s.light == REMEMBER);
    CHECK(say(s, "use meet", &changed) == "ok use: meet\nMute Key 0.1\none: ctrl+d\ntwo: ctrl+e\nlong: hold space\nlight: remember\nready\n" && changed);
    CHECK(say(s, "use meet", &changed).rfind("ok use: meet", 0) == 0 && !changed);
    CHECK(say(s, "USE Teams-Mac", &changed).find("one: win+shift+m\ntwo: win+shift+o\nlong: hold alt+space") != std::string::npos && changed);
    CHECK(say(s, "use skype", &changed).rfind("error: I do not know that set", 0) == 0 && !changed);
    CHECK(say(s, "use", &changed).rfind("error: ", 0) == 0 && !changed);
    CHECK(say(s, "defaults", &changed).find("one: alt+a\ntwo: alt+v\nlong: hold space\nlight: flash") != std::string::npos && changed);
    CHECK(say(s, "defaults", &changed).rfind("ok defaults", 0) == 0 && !changed);
    CHECK(say(s, "", &changed) == "ready\n" && !changed);
    CHECK(say(s, "   ", &changed) == "ready\n" && !changed);
    CHECK(say(s, "hello", &changed).rfind("commands: status", 0) == 0 && !changed);
    CHECK(say(s, "  status  ", &changed).rfind("Mute Key 0.1", 0) == 0);
    std::string longLine(200, 'a');
    CHECK(say(s, longLine.c_str(), &changed) == "error: That line is too long.\nready\n" && !changed);

    // the list of sets: every line can be read back, and gives the set it names
    std::string sets = say(s, "sets");
    CHECK(endsReady(sets) && sets.size() + 200 < REPLY_ROOM);
    size_t lines = 0, at = 0;
    while (true) {
      size_t end = sets.find('\n', at);
      if (end == std::string::npos) break;
      std::string l = sets.substr(at, end - at);
      at = end + 1;
      if (l == "ready") break;
      CHECK(l.rfind("set ", 0) == 0);
      std::vector<std::string> f;
      size_t a = 4;
      for (size_t bar; (bar = l.find(" | ", a)) != std::string::npos; a = bar + 3) f.push_back(l.substr(a, bar - a));
      f.push_back(l.substr(a));
      CHECK(f.size() == 5);
      if (f.size() != 5 || lines >= 10) break;
      const Preset& p = PRESETS[lines];
      CHECK(f[0] == p.name && f[1] == p.words && f[2] == p.one && f[3] == p.two && f[4] == p.held);
      Settings one;
      CHECK(say(one, ("use " + f[0]).c_str()).rfind("ok use: ", 0) == 0);
      CHECK(text(one.one) == spelled(f[2].c_str()) && text(one.two) == spelled(f[3].c_str()) && text(one.held) == spelled(f[4].c_str()));
      lines++;
    }
    CHECK(lines == 10);

    std::string keys = say(s, "keys");
    CHECK(endsReady(keys));
    for (size_t i = 0; i < 23; i++) CHECK(keys.find(KEYS[i].name) != std::string::npos);
    for (const Named& m : MEDIAS) CHECK(keys.find(m.name) != std::string::npos);

    // every answer ends with "ready", whatever comes in
    uint32_t seed = 5;
    int unfinished = 0;
    const char* words[] = {"status", "one", "two", "long", "use", "light", "sets", "keys", "defaults", "hold", "ctrl+", "alt+a", "zoom", "meet-mac", "nothing", "+", "f13", "mute", "flash", "remember", " ", "x"};
    for (int i = 0; i < 4000; i++) {
      std::string l;
      int n = 1 + (int)((seed = seed * 1664525u + 1013904223u) >> 28) % 4;
      for (int k = 0; k < n; k++) {
        seed = seed * 1664525u + 1013904223u;
        l += words[(seed >> 8) % (sizeof words / sizeof words[0])];
        if (k + 1 < n) l += ' ';
      }
      std::string r = say(s, l.c_str());
      if (!endsReady(r) || r.size() + 1 >= REPLY_ROOM) unfinished++;
      if (!allowed(s.one, false) || !allowed(s.two, false) || !allowed(s.held, true) || s.light > REMEMBER) unfinished++;
      uint8_t b[SAVED];
      Settings t;
      pack(s, b);
      if (!unpack(b, t) || !t.one.same(s.one) || !t.held.same(s.held)) unfinished++;     // whatever was typed can be kept and read back
    }
    CHECK(unfinished == 0);
  }

  // ---------------------------------------------------------------- the light that remembers
  {
    Bench b;
    b.k.set.light = REMEMBER;
    b.run(100);
    b.press(80); b.run(800);
    CHECK(b.k.remembered);
    b.press(60); b.run(100); b.press(60); b.run(800);   // two presses do not move it
    CHECK(b.k.remembered);
    b.press(1500); b.run(800);                          // nor does a hold
    CHECK(b.k.remembered);
    b.press(80); b.run(800);
    CHECK(!b.k.remembered && b.k.presses == 4);
  }

  if (failed) { printf("mute: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("mute: all %d checks passed\n", checks);
  return 0;
}
