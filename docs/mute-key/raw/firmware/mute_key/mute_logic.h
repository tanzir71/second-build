// Mute Key: the rules. There is no Arduino in this file, so the same rules run in the tests on a computer.
//
//   1. what the computer is told the board is (a keyboard with media keys)
//   2. shortcuts as text, such as "ctrl+shift+m", and back
//   3. the ready-made sets for meeting programs
//   4. the settings, and how they are kept in the flash
//   5. the button: one press, two presses, a long hold
//   6. what goes to the computer, and when
//   7. the words over the serial port
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace mutekey {

// ---------------------------------------------------------------- 1. what the computer is told
// Report 1 is a keyboard: 8 bits for ctrl, shift, alt and win, one empty byte, and up to 6 keys.
// Report 2 is one media key, such as "sound off" or "play".
static const uint8_t REPORT_DESC[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x05, 0x07, 0x19, 0x00, 0x2A, 0xFF, 0x00, 0x81, 0x00,
    0xC0,
    0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x02,
    0x15, 0x00, 0x26, 0xFF, 0x03, 0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00,
    0xC0};
static const uint8_t KEY_REPORT = 1, MEDIA_REPORT = 2;
static const uint8_t KEY_BYTES = 9, MEDIA_BYTES = 3;      // with the report number in front
static const uint8_t REPORT_MAX = 9;

// ---------------------------------------------------------------- 2. shortcuts as text
enum Kind : uint8_t { NOTHING = 0, KEY = 1, MEDIA = 2 };

struct Shortcut {
  uint8_t kind = NOTHING;
  uint8_t mods = 0;      // bit 0 ctrl, 1 shift, 2 alt, 3 win, and bits 4 to 7 the same four on the right side
  uint16_t use = 0;      // the number of the key in the USB tables. 0 with mods set: the modifier keys alone
  bool hold = false;     // keep it down while the button is down. Only the long press may do this
  bool same(const Shortcut& o) const { return kind == o.kind && mods == o.mods && use == o.use && hold == o.hold; }
};

struct Named {
  const char* name;
  uint16_t use;
};
static const Named MODS[] = {{"win", 0x08}, {"ctrl", 0x01}, {"alt", 0x04}, {"shift", 0x02}, {"rwin", 0x80}, {"rctrl", 0x10}, {"ralt", 0x40}, {"rshift", 0x20},
                             {"control", 0x01}, {"option", 0x04}, {"opt", 0x04}, {"cmd", 0x08}, {"command", 0x08}, {"super", 0x08}, {"meta", 0x08}, {"gui", 0x08},
                             {"altgr", 0x40}};
static const size_t MODS_OWN = 8;                                             // the first eight are the names it answers with, in this order
static const Named KEYS[] = {{"enter", 0x28}, {"esc", 0x29}, {"backspace", 0x2A}, {"tab", 0x2B}, {"space", 0x2C}, {"minus", 0x2D}, {"equals", 0x2E},
                             {"comma", 0x36}, {"period", 0x37}, {"slash", 0x38}, {"printscreen", 0x46}, {"scrolllock", 0x47}, {"pause", 0x48},
                             {"insert", 0x49}, {"home", 0x4A}, {"pageup", 0x4B}, {"delete", 0x4C}, {"end", 0x4D}, {"pagedown", 0x4E},
                             {"right", 0x4F}, {"left", 0x50}, {"down", 0x51}, {"up", 0x52}, {"escape", 0x29}, {"return", 0x28}, {"del", 0x4C}};
static const Named MEDIAS[] = {{"mute", 0xE2}, {"volup", 0xE9}, {"voldown", 0xEA}, {"play", 0xCD}, {"next", 0xB5}, {"prev", 0xB6}, {"stop", 0xB7}};

template <size_t N>
inline bool lookUp(const Named (&table)[N], const char* word, uint16_t& use) {
  for (size_t i = 0; i < N; ++i)
    if (!strcmp(table[i].name, word)) { use = table[i].use; return true; }
  return false;
}

// One word that is a key: a letter, a digit, f1 to f24, or a name from KEYS.
inline bool keyWord(const char* w, uint16_t& use) {
  size_t n = strlen(w);
  if (n == 1 && w[0] >= 'a' && w[0] <= 'z') { use = 0x04 + (w[0] - 'a'); return true; }
  if (n == 1 && w[0] >= '1' && w[0] <= '9') { use = 0x1E + (w[0] - '1'); return true; }
  if (n == 1 && w[0] == '0') { use = 0x27; return true; }
  if (w[0] == 'f' && n >= 2 && n <= 3) {
    int f = 0;
    for (size_t i = 1; i < n; ++i) {
      if (w[i] < '0' || w[i] > '9') return lookUp(KEYS, w, use);
      f = f * 10 + (w[i] - '0');
    }
    if (w[1] == '0' || f < 1 || f > 24) return false;
    use = f <= 12 ? 0x3A + (f - 1) : 0x68 + (f - 13);
    return true;
  }
  return lookUp(KEYS, w, use);
}

// Text to a shortcut. On a mistake it returns false and `why` says what was wrong, in plain words.
inline bool parse(const char* text, Shortcut& out, const char*& why) {
  Shortcut s;
  char word[16];
  size_t n = 0;
  bool anyWord = false, key = false;
  const char* p = text;
  while (*p == ' ') ++p;
  if (!strncmp(p, "hold ", 5) || !strncmp(p, "HOLD ", 5) || !strncmp(p, "Hold ", 5)) { s.hold = true; p += 5; }
  for (;; ++p) {
    char c = *p;
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (c != '+' && c != 0) {
      if (c == ' ' || c == '\t') continue;
      if (n >= sizeof(word) - 1) { why = "That word is too long to be a key."; return false; }
      word[n++] = c;
      continue;
    }
    word[n] = 0;
    if (n == 0) { why = anyWord || c == '+' ? "There is a + with nothing next to it." : "Type a shortcut, such as ctrl+shift+m, or the word nothing."; return false; }
    n = 0;
    anyWord = true;
    uint16_t use = 0;
    if (!strcmp(word, "nothing") || !strcmp(word, "none")) {
      if (c != 0 || s.mods || key || s.hold) { why = "The word nothing stands alone."; return false; }
      out = Shortcut();
      return true;
    }
    if (lookUp(MODS, word, use)) {
      if (s.kind == MEDIA) { why = "A media key takes no ctrl, shift, alt or win."; return false; }
      s.mods |= (uint8_t)use;
      s.kind = KEY;
    } else if (keyWord(word, use) || lookUp(MEDIAS, word, use)) {
      bool media = !keyWord(word, use);
      if (media) lookUp(MEDIAS, word, use);
      if (key) { why = "One key only, with ctrl, shift, alt or win in front of it."; return false; }
      if (media && s.mods) { why = "A media key takes no ctrl, shift, alt or win."; return false; }
      key = true;
      s.kind = media ? MEDIA : KEY;
      s.use = use;
    } else {
      why = "I do not know that key. Type keys for the list.";
      return false;
    }
    if (c == 0) break;
  }
  out = s;
  return true;
}

struct Text {                                  // a piece of text that cannot run past its end
  char* at;
  size_t room, n = 0;
  Text(char* buffer, size_t size) : at(buffer), room(size) { if (room) at[0] = 0; }
  void add(const char* s) {
    while (*s && n + 1 < room) at[n++] = *s++;
    if (room) at[n] = 0;
  }
  void number(uint32_t v) {
    char d[11];
    size_t k = 0;
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (k && n + 1 < room) at[n++] = d[--k];
    if (room) at[n] = 0;
  }
};

// A shortcut to text, always spelled the same way.
inline void format(const Shortcut& s, Text& t) {
  if (s.kind == NOTHING) { t.add("nothing"); return; }
  if (s.hold) t.add("hold ");
  bool first = true;
  for (size_t i = 0; i < MODS_OWN; ++i)
    if (s.mods & MODS[i].use) { if (!first) t.add("+"); t.add(MODS[i].name); first = false; }
  if (s.kind == MEDIA) {
    for (const Named& m : MEDIAS) if (m.use == s.use) { t.add(m.name); return; }
    t.add("?");
    return;
  }
  if (!s.use) return;
  if (!first) t.add("+");
  char w[4] = {0, 0, 0, 0};
  if (s.use >= 0x04 && s.use <= 0x1D) w[0] = (char)('a' + (s.use - 0x04));
  else if (s.use >= 0x1E && s.use <= 0x26) w[0] = (char)('1' + (s.use - 0x1E));
  else if (s.use == 0x27) w[0] = '0';
  if (w[0]) { t.add(w); return; }
  int f = s.use >= 0x3A && s.use <= 0x45 ? s.use - 0x3A + 1 : s.use >= 0x68 && s.use <= 0x73 ? s.use - 0x68 + 13 : 0;
  if (f) { t.add("f"); t.number((uint32_t)f); return; }
  for (const Named& k : KEYS) if (k.use == s.use) { t.add(k.name); return; }
  t.add("?");
}

// ---------------------------------------------------------------- 3. ready-made sets
struct Preset {
  const char* name;
  const char* words;
  const char* one;
  const char* two;
  const char* held;
};
static const Preset PRESETS[] = {
    {"zoom", "Zoom on Windows or Linux", "alt+a", "alt+v", "hold space"},
    {"zoom-mac", "Zoom on a Mac", "cmd+shift+a", "cmd+shift+v", "hold space"},
    {"meet", "Google Meet on Windows, Linux or a Chromebook", "ctrl+d", "ctrl+e", "hold space"},
    {"meet-mac", "Google Meet on a Mac", "cmd+d", "cmd+e", "hold space"},
    {"teams", "Microsoft Teams on Windows", "ctrl+shift+m", "ctrl+shift+o", "hold ctrl+space"},
    {"teams-mac", "Microsoft Teams on a Mac", "cmd+shift+m", "cmd+shift+o", "hold option+space"},
    {"discord", "Discord on Windows or Linux", "ctrl+shift+m", "ctrl+shift+d", "nothing"},
    {"discord-mac", "Discord on a Mac", "cmd+shift+m", "cmd+shift+d", "nothing"},
    {"music", "Music: play or pause, the next song, sound off", "play", "next", "mute"},
    {"own", "Keys no keyboard has, for a program where you pick the shortcut", "f13", "f14", "hold f15"}};

// ---------------------------------------------------------------- 4. the settings
enum Light : uint8_t { FLASH = 0, REMEMBER = 1 };

struct Settings {
  Shortcut one, two, held;
  uint8_t light = FLASH;

  bool use(const Preset& p) {
    Settings s = *this;
    const char* why = nullptr;
    if (!parse(p.one, s.one, why) || !parse(p.two, s.two, why) || !parse(p.held, s.held, why)) return false;
    *this = s;
    return true;
  }
  void defaults() {
    *this = Settings();
    use(PRESETS[0]);
  }
};

inline uint32_t crc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

static const size_t SAVED = 24;                // bytes in the flash

inline bool allowed(const Shortcut& s, bool mayHold) {
  if (s.kind > MEDIA) return false;
  if (s.kind == NOTHING) return !s.mods && !s.use && !s.hold;
  if (s.hold && !mayHold) return false;
  if (s.kind == MEDIA) {
    if (s.mods) return false;
    for (const Named& m : MEDIAS) if (m.use == s.use) return true;
    return false;
  }
  if (!s.use) return s.mods != 0;
  return (s.use >= 0x04 && s.use <= 0x52) || (s.use >= 0x68 && s.use <= 0x73);
}

inline void pack(const Settings& s, uint8_t out[SAVED]) {
  memset(out, 0, SAVED);
  memcpy(out, "MKEY", 4);
  out[4] = 1;                                  // the version of this layout
  out[5] = s.light;
  const Shortcut* three[3] = {&s.one, &s.two, &s.held};
  for (int i = 0; i < 3; ++i) {
    uint8_t* p = out + 6 + 4 * i;
    p[0] = three[i]->kind;
    p[1] = three[i]->mods;
    p[2] = (uint8_t)(three[i]->use & 0xFF);
    p[3] = (uint8_t)(three[i]->use >> 8);
  }
  out[18] = s.held.hold ? 1 : 0;
  uint32_t c = crc32(out, 20);
  for (int i = 0; i < 4; ++i) out[20 + i] = (uint8_t)(c >> (8 * i));
}

// False when the bytes are not settings this program wrote: a new board, a cut-off write, or another program's data.
inline bool unpack(const uint8_t in[SAVED], Settings& s) {
  if (memcmp(in, "MKEY", 4) || in[4] != 1 || in[5] > REMEMBER || in[18] > 1 || in[19] != 0) return false;
  uint32_t c = 0;
  for (int i = 0; i < 4; ++i) c |= (uint32_t)in[20 + i] << (8 * i);
  if (c != crc32(in, 20)) return false;
  Settings t;
  t.light = in[5];
  Shortcut* three[3] = {&t.one, &t.two, &t.held};
  for (int i = 0; i < 3; ++i) {
    const uint8_t* p = in + 6 + 4 * i;
    three[i]->kind = p[0];
    three[i]->mods = p[1];
    three[i]->use = (uint16_t)(p[2] | (p[3] << 8));
  }
  t.held.hold = in[18] == 1;
  if (!allowed(t.one, false) || !allowed(t.two, false) || !allowed(t.held, true)) return false;
  s = t;
  return true;
}

// ---------------------------------------------------------------- 5. the button
enum Event : uint8_t { NO_EVENT = 0, ONE, TWO, HELD_START, HELD_END };

// Feed it the button, a hundred times a second or so. It answers with what the hand did.
// It waits no longer than it must: with nothing set for two presses, one press acts as the finger lifts;
// with nothing set for a hold either, it acts as the finger comes down.
struct Button {
  uint32_t debounceMs = 20;      // the button has to stay one way this long before it counts
  uint32_t longMs = 500;         // down this long is a hold
  uint32_t gapMs = 300;          // a second press has to start this soon after the first ended
  bool useTwo = true, useHeld = true;

  enum State : uint8_t { IDLE, DOWN1, WAIT2, HOLDING, SPENT };
  State state = IDLE;
  bool down = false, raw = false;
  uint32_t rawSince = 0, mark = 0;

  Event feed(bool rawDown, uint32_t now) {
    if (rawDown != raw) { raw = rawDown; rawSince = now; }
    bool changed = false;
    if (raw != down && (uint32_t)(now - rawSince) >= debounceMs) { down = raw; changed = true; }
    bool pressed = changed && down, lifted = changed && !down;
    switch (state) {
      case IDLE:
        if (!pressed) break;
        if (!useTwo && !useHeld) { state = SPENT; return ONE; }
        state = DOWN1;
        mark = now;
        break;
      case DOWN1:
        if (lifted) {
          if (!useTwo) { state = IDLE; return ONE; }
          state = WAIT2;
          mark = now;
        } else if (useHeld && (uint32_t)(now - mark) >= longMs) {
          state = HOLDING;
          return HELD_START;
        }
        break;
      case WAIT2:
        if (pressed) { state = SPENT; return TWO; }
        if ((uint32_t)(now - mark) >= gapMs) { state = IDLE; return ONE; }
        break;
      case HOLDING:
        if (lifted) { state = IDLE; return HELD_END; }
        break;
      case SPENT:
        if (lifted) state = IDLE;
        break;
    }
    return NO_EVENT;
  }
};

// ---------------------------------------------------------------- 6. what goes to the computer
inline uint8_t downReport(const Shortcut& s, uint8_t out[REPORT_MAX]) {
  memset(out, 0, REPORT_MAX);
  if (s.kind == MEDIA) {
    out[0] = MEDIA_REPORT;
    out[1] = (uint8_t)(s.use & 0xFF);
    out[2] = (uint8_t)(s.use >> 8);
    return MEDIA_BYTES;
  }
  out[0] = KEY_REPORT;
  out[1] = s.mods;
  out[3] = (uint8_t)s.use;
  return KEY_BYTES;
}
inline uint8_t upReport(uint8_t kind, uint8_t out[REPORT_MAX]) {
  memset(out, 0, REPORT_MAX);
  out[0] = kind == MEDIA ? MEDIA_REPORT : KEY_REPORT;
  return kind == MEDIA ? MEDIA_BYTES : KEY_BYTES;
}

// A short line of reports that wait their turn. A tap is "down", a moment, then "up".
// A "down" that could not leave in time is thrown away, with its "up": a shortcut that arrives late would
// switch your microphone when you no longer expect it. An "up" is never thrown away, so no key stays down.
struct Line {
  static const size_t ROOM = 8;
  static const uint32_t TAP_MS = 40;           // how long a tapped key stays down
  static const uint32_t STALE_MS = 700;        // a "down" older than this is thrown away
  struct Step {
    bool isDown;
    Shortcut what;
    uint32_t born, wait;
  };
  Step steps[ROOM];
  size_t head = 0, count = 0;
  uint32_t lastSent = 0;
  bool anySent = false;
  uint32_t dropped = 0;

  bool put(bool isDown, const Shortcut& s, uint32_t now, uint32_t wait) {
    if (count == ROOM) return false;
    steps[(head + count++) % ROOM] = Step{isDown, s, now, wait};
    return true;
  }
  bool tap(const Shortcut& s, uint32_t now) {
    if (s.kind == NOTHING) return true;
    if (count + 2 > ROOM) { ++dropped; return false; }
    put(true, s, now, 10);
    put(false, s, now, TAP_MS);
    return true;
  }
  bool press(const Shortcut& s, uint32_t now) {
    if (s.kind == NOTHING) return true;
    if (count + 2 > ROOM) { ++dropped; return false; }     // room for its "up" has to be left as well
    return put(true, s, now, 10);
  }
  bool release(const Shortcut& s, uint32_t now) {
    if (s.kind == NOTHING) return true;
    return put(false, s, now, 10);                         // press() left room for this
  }

  // Call often. When a report is due it is copied to `out` and its length returned. Then try to send it,
  // and call sent() only if it left. Without sent() the same report comes again.
  uint8_t due(uint32_t now, uint8_t out[REPORT_MAX], bool& isDown) {
    while (count) {
      Step& s = steps[head];
      if (s.isDown && (uint32_t)(now - s.born) > STALE_MS) {
        bool own = count > 1 && !steps[(head + 1) % ROOM].isDown;
        head = (head + (own ? 2 : 1)) % ROOM;
        count -= own ? 2 : 1;
        ++dropped;
        continue;
      }
      if (anySent && (uint32_t)(now - lastSent) < s.wait) return 0;
      isDown = s.isDown;
      return s.isDown ? downReport(s.what, out) : upReport(s.what.kind, out);
    }
    return 0;
  }
  void sent(uint32_t now) {
    if (!count) return;
    head = (head + 1) % ROOM;
    --count;
    lastSent = now;
    anySent = true;
  }
};

// The button and the line together: this is what the board runs.
struct MuteKey {
  Settings set;
  Button button;
  Line line;
  bool remembered = false;       // the light in "remember" mode: on after one press, off after the next
  bool holding = false;
  uint32_t presses = 0;

  void apply() {
    button.useTwo = set.two.kind != NOTHING;
    button.useHeld = set.held.kind != NOTHING;
  }
  Event tick(bool rawDown, uint32_t now) {
    Event e = button.feed(rawDown, now);
    if (e == ONE) {
      ++presses;
      if (line.tap(set.one, now)) remembered = !remembered;
    } else if (e == TWO) {
      ++presses;
      line.tap(set.two, now);
    } else if (e == HELD_START) {
      ++presses;
      if (set.held.hold) holding = line.press(set.held, now);
      else line.tap(set.held, now);
    } else if (e == HELD_END) {
      if (holding) line.release(set.held, now);
      holding = false;
    }
    return e;
  }
};

// ---------------------------------------------------------------- 7. the words over the serial port
// Every answer ends with the line "ready", so a program that reads it knows where the answer stops.
static const size_t REPLY_ROOM = 2000;         // the longest answer, the list of sets, fits in this with room to spare
inline void status(const Settings& s, Text& t, const char* version) {
  t.add("Mute Key ");
  t.add(version);
  t.add("\none: ");
  format(s.one, t);
  t.add("\ntwo: ");
  format(s.two, t);
  t.add("\nlong: ");
  format(s.held, t);
  t.add("\nlight: ");
  t.add(s.light == REMEMBER ? "remember" : "flash");
  t.add("\n");
}

// Returns true when the settings changed, so the board knows to save them.
inline bool command(const char* line, Settings& s, Text& t, const char* version) {
  char low[80];
  size_t n = 0;
  while (*line == ' ') ++line;
  for (; line[n] && n < sizeof(low) - 1; ++n) low[n] = (line[n] >= 'A' && line[n] <= 'Z') ? (char)(line[n] - 'A' + 'a') : line[n];
  if (line[n]) { t.add("error: That line is too long.\nready\n"); return false; }
  while (n && (low[n - 1] == ' ' || low[n - 1] == '\t')) --n;
  low[n] = 0;
  char* rest = strchr(low, ' ');
  if (rest) { *rest++ = 0; while (*rest == ' ') ++rest; }
  const char* arg = rest ? rest : "";
  bool changed = false;
  const char* why = nullptr;

  if (!low[0]) {
    t.add("ready\n");
    return false;
  }
  if (!strcmp(low, "status")) {
    status(s, t, version);
  } else if (!strcmp(low, "one") || !strcmp(low, "two") || !strcmp(low, "long")) {
    Shortcut sc;
    Shortcut& to = low[0] == 'o' ? s.one : low[0] == 't' ? s.two : s.held;
    if (!parse(arg, sc, why)) { t.add("error: "); t.add(why); t.add("\n"); }
    else if (sc.hold && low[0] != 'l') t.add("error: Only the long press can hold a key down.\n");
    else {
      changed = !to.same(sc);
      to = sc;
      t.add("ok ");
      t.add(low);
      t.add(": ");
      format(to, t);
      t.add("\n");
    }
  } else if (!strcmp(low, "use")) {
    const Preset* found = nullptr;
    for (const Preset& p : PRESETS) if (!strcmp(p.name, arg)) found = &p;
    if (!found) t.add("error: I do not know that set. Type sets for the list.\n");
    else {
      Settings before = s;
      s.use(*found);
      changed = !(before.one.same(s.one) && before.two.same(s.two) && before.held.same(s.held));
      t.add("ok use: ");
      t.add(found->name);
      t.add("\n");
      status(s, t, version);
    }
  } else if (!strcmp(low, "light")) {
    if (!strcmp(arg, "flash") || !strcmp(arg, "remember")) {
      uint8_t l = arg[0] == 'r' ? REMEMBER : FLASH;
      changed = s.light != l;
      s.light = l;
      t.add("ok light: ");
      t.add(arg);
      t.add("\n");
    } else t.add("error: Type light flash, or light remember.\n");
  } else if (!strcmp(low, "sets")) {
    for (const Preset& p : PRESETS) {
      t.add("set ");
      t.add(p.name);
      t.add(" | ");
      t.add(p.words);
      t.add(" | ");
      t.add(p.one);
      t.add(" | ");
      t.add(p.two);
      t.add(" | ");
      t.add(p.held);
      t.add("\n");
    }
  } else if (!strcmp(low, "keys")) {
    t.add("keys: a to z, 0 to 9, f1 to f24");
    for (size_t i = 0; i < 23; ++i) { t.add(", "); t.add(KEYS[i].name); }
    t.add("\nin front of a key: ctrl, shift, alt, win (cmd on a Mac), and rctrl, rshift, ralt, rwin for the right side\nmedia keys:");
    for (const Named& m : MEDIAS) { t.add(" "); t.add(m.name); }
    t.add("\n");
  } else if (!strcmp(low, "defaults")) {
    Settings before = s;
    s.defaults();
    changed = !(before.one.same(s.one) && before.two.same(s.two) && before.held.same(s.held) && before.light == s.light);
    t.add("ok defaults\n");
    status(s, t, version);
  } else {
    t.add("commands: status | sets | use zoom | one alt+a | two alt+v | long hold space | light flash | light remember | keys | defaults\n");
  }
  t.add("ready\n");
  return changed;
}

}  // namespace mutekey
