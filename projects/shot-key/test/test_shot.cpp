// Checks on a computer what Shot Key sends to a phone, and when.
//   g++ -std=c++17 test_shot.cpp -o test_shot && ./test_shot
// A pretend finger presses the button, a pretend phone writes down every key it gets.
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <vector>

#include "../firmware/shot_key/press_logic.h"
#include "../firmware/shot_key/shot_logic.h"

using namespace shot;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// ---- a second way to work out the same thing, written apart from the rules --------------------
// It keeps true time and a list of the photos still to come.
struct Got { Send what; uint64_t at; };

struct Second {
  Plan plan;
  std::deque<uint64_t> list;       // a long press: the times of its photos
  bool every = false;
  uint64_t next = 0, downAt = 0;
  uint32_t count = 0;
  bool down = false;
  std::vector<Got> got;
  void tick(Press p, bool linked, uint64_t t) {
    if (!linked) { list.clear(); every = false; down = false; return; }
    const bool running = every || !list.empty();
    if (down) {
      if (p != NO_PRESS && running) { list.clear(); every = false; }
      if (t - downAt >= plan.tapMs) { down = false; got.push_back({KEY_UP, t}); }
      return;
    }
    if (p != NO_PRESS) {
      if (running) { list.clear(); every = false; return; }
      if (p == SHORT) { fire(t); return; }
      if (p == LONG) { for (uint32_t i = 0; i < plan.shots; i++) list.push_back(t + plan.waitS * 1000ull + i * plan.gapS * 1000ull); return; }
      every = true; count = 0; next = t;
    }
    if (!list.empty() && t >= list.front()) { list.pop_front(); fire(t); return; }
    if (every && t >= next) {
      count++;
      next += plan.everyS * 1000ull;
      if (plan.stopAfter && count >= plan.stopAfter) every = false;
      fire(t);
    }
  }
  void fire(uint64_t t) { down = true; downAt = t; got.push_back({KEY_DOWN, t}); }
};

// ---- the pretend finger, board and phone ------------------------------------------------------
struct Bench {
  Remote remote;
  press::Button button;
  uint64_t t;                 // the true time, which never runs over
  uint32_t step = 4;
  bool linked = true, level = false;
  std::vector<Got> got;       // every key the phone was sent
  std::vector<std::pair<Press, uint64_t>> pressed;   // every press the button reported
  int lightOnTicks = 0, lightEdges = 0;
  bool lightWas = false;
  int sentWhileGone = 0;
  Second *second = nullptr;   // when set, it is fed the same presses, tick by tick

  explicit Bench(uint64_t start = 5000) : t(start) {}
  void run(uint64_t ms) {
    for (const uint64_t end = t + ms; t < end; t += step) {
      const uint32_t now = (uint32_t)t;
      const int what = button.tick(level, now);
      const Press p = what >= 1 ? SHORT : what == press::LONG_HOLD ? LONG : what == press::VERY_LONG_HOLD ? VERY_LONG : NO_PRESS;
      if (p != NO_PRESS) pressed.push_back({p, t});
      if (second) second->tick(p, linked, t);
      const Send s = remote.tick(p, linked, now);
      if (s != NOTHING) { got.push_back({s, t}); if (!linked) sentWhileGone++; }
      const bool light = remote.light(linked, button.holding(now), now);
      if (light) lightOnTicks++;
      if (light && !lightWas) lightEdges++;
      lightWas = light;
    }
  }
  void hold(uint64_t ms, uint64_t after = 100) { level = true; run(ms); level = false; run(after); }
  std::vector<uint64_t> photos() const { std::vector<uint64_t> v; for (auto &g : got) if (g.what == KEY_DOWN) v.push_back(g.at); return v; }
  void forgetLight() { lightOnTicks = lightEdges = 0; lightWas = false; }
  // Every key that went down came up again, after the right time, and never two downs in a row.
  bool tidy() const {
    for (size_t i = 0; i < got.size(); i++) {
      const bool wantDown = i % 2 == 0;
      if ((got[i].what == KEY_DOWN) != wantDown) return false;
      if (!wantDown) {
        const uint64_t held = got[i].at - got[i - 1].at;
        if (held < remote.plan.tapMs || held > remote.plan.tapMs + 2 * step) return false;
      }
    }
    return got.size() % 2 == 0;
  }
};
static bool near(uint64_t a, uint64_t b, uint64_t slack = 8) { return a + slack >= b && b + slack >= a; }

// ---- reading the description the phone gets ---------------------------------------------------
struct Seen { int inputBits = 0, reportId = -1, collections = 0, depth = 0; bool consumerRemote = false, keyboard = false; std::vector<int> usages; };
static Seen readMap(const uint8_t *m, size_t n) {
  Seen s;
  int page = 0, size = 0, count = 0;
  std::vector<int> usages;
  for (size_t i = 0; i < n;) {
    const uint8_t head = m[i];
    const int len = (head & 3) == 3 ? 4 : (head & 3);
    int v = 0;
    for (int k = 0; k < len; k++) v |= m[i + 1 + k] << (8 * k);
    switch (head & 0xFC) {
      case 0x04: page = v; if (v == 0x07) s.keyboard = true; break;
      case 0x08: usages.push_back(v); if (page == 0x01 && v == 0x06) s.keyboard = true; break;
      case 0xA0: if (page == 0x0C && !usages.empty() && usages.back() == 0x01) s.consumerRemote = true; s.collections++; s.depth++; usages.clear(); break;
      case 0xC0: s.depth--; break;
      case 0x84: s.reportId = v; break;
      case 0x74: size = v; break;
      case 0x94: count = v; break;
      case 0x80: s.inputBits += size * count; if (!(v & 1)) for (int u : usages) s.usages.push_back(page * 0x10000 + u); usages.clear(); break;
      default: break;
    }
    i += 1 + len;
  }
  return s;
}

int main() {
  // ---- what the phone is told ----
  {
    const Seen s = readMap(REPORT_MAP, sizeof REPORT_MAP);
    CHECK(s.consumerRemote && s.collections == 1 && s.depth == 0);
    CHECK(s.reportId == REPORT_ID);
    CHECK(s.inputBits == 8);                                   // one byte after the number of the message
    CHECK(s.usages.size() == 2 && s.usages[0] == 0x0C00E9 && s.usages[1] == 0x0C00EA);   // louder, then quieter
    CHECK(!s.keyboard);                                        // no keyboard, so the phone keeps its own keys on the screen
    CHECK(report(LOUDER, true) == 0x01 && report(QUIETER, true) == 0x02);
    CHECK(report(LOUDER, false) == 0 && report(QUIETER, false) == 0);
  }

  // ---- a short press: one photo, now ----
  {
    Bench b;
    b.hold(120, 400);
    const auto p = b.photos();
    CHECK(p.size() == 1 && b.tidy());
    CHECK(p.size() == 1 && near(p[0], 5000 + 120 + 30, 12));   // when the finger lifts, plus the 30 ms the contact needs to settle
    CHECK(b.got.size() == 2 && b.got[1].at - b.got[0].at >= 80 && b.got[1].at - b.got[0].at <= 88);
    CHECK(b.remote.total == 1 && b.remote.mode == IDLE);
    b.hold(100, 300); b.hold(100, 300); b.hold(100, 300);
    CHECK(b.photos().size() == 4 && b.tidy() && b.remote.total == 4);
  }

  // ---- a long press: wait ten seconds, then three photos two seconds apart ----
  {
    Bench b;
    b.hold(700, 0);
    b.run(60);
    CHECK(b.remote.mode == WAITING && b.photos().empty());
    CHECK(b.remote.secondsLeft((uint32_t)b.t) == 10);
    const uint64_t start = b.pressed.at(0).second;
    b.run(4000);
    CHECK(b.remote.secondsLeft((uint32_t)b.t) == 6 && b.photos().empty());
    b.run(5800);
    CHECK(b.remote.secondsLeft((uint32_t)b.t) == 1 && b.photos().empty());
    b.run(600);
    CHECK(b.photos().size() == 1 && b.remote.mode == SERIES && b.remote.secondsLeft((uint32_t)b.t) == 0);
    b.run(20000);
    const auto p = b.photos();
    CHECK(p.size() == 3 && b.tidy() && b.remote.mode == IDLE);
    CHECK(p.size() == 3 && near(p[0], start + 10000) && near(p[1], start + 12000) && near(p[2], start + 14000));
    b.hold(100, 300);                                          // and it is an ordinary button again
    CHECK(b.photos().size() == 4);
  }
  {  // a press while it waits stops it. The press that stops takes no photo
    Bench b;
    b.hold(700, 3000);
    b.hold(100, 30000);
    CHECK(b.photos().empty() && b.remote.mode == IDLE && b.got.empty());
    b.hold(100, 300);
    CHECK(b.photos().size() == 1 && b.tidy());
  }
  {  // a press between the photos stops the rest
    Bench b;
    b.hold(700, 10500);
    CHECK(b.photos().size() == 1 && b.remote.mode == SERIES);
    b.hold(100, 30000);
    CHECK(b.photos().size() == 1 && b.remote.mode == IDLE && b.tidy());
  }
  {  // a long press, or a very long one, stops it too and starts nothing new
    Bench b;
    b.hold(700, 3000);
    b.hold(900, 30000);
    CHECK(b.photos().empty() && b.remote.mode == IDLE);
    b.hold(700, 3000);
    b.hold(2500, 30000);
    CHECK(b.photos().empty() && b.remote.mode == IDLE);
  }
  {  // a press in the 80 ms while the key is down still stops it, and the key still comes up
    Bench b;
    b.remote.plan.tapMs = 300;
    b.hold(700, 0);
    const uint64_t start = (b.run(60), b.pressed.at(0).second);
    b.run(start + 10000 - b.t - 150);                          // 150 ms before the first photo
    b.hold(120, 0);                                            // the press ends about on the photo
    b.run(40000);
    CHECK(b.photos().size() <= 1 && b.remote.mode == IDLE && b.tidy());
  }
  {  // other numbers in config.h
    Bench b;
    b.remote.plan.waitS = 3; b.remote.plan.shots = 5; b.remote.plan.gapS = 1;
    b.hold(700, 0);
    b.run(60);
    const uint64_t start = b.pressed.at(0).second;
    b.run(20000);
    const auto p = b.photos();
    CHECK(p.size() == 5 && b.tidy());
    for (size_t i = 0; i < p.size(); i++) CHECK(near(p[i], start + 3000 + 1000 * i));
  }
  {  // one photo after the wait
    Bench b;
    b.remote.plan.shots = 1;
    b.hold(700, 30000);
    CHECK(b.photos().size() == 1 && b.remote.mode == IDLE && b.tidy());
  }

  // ---- a very long press: one photo every five seconds ----
  {
    Bench b;
    b.hold(2300, 0);
    b.run(60);
    CHECK(b.remote.mode == EVERY);
    const uint64_t start = b.pressed.at(0).second;
    b.run(start + 60500 - b.t);
    auto p = b.photos();
    CHECK(p.size() == 13 && b.tidy());                         // at 0, 5, 10 ... 60 seconds
    for (size_t i = 0; i < p.size(); i++) CHECK(near(p[i], start + 5000 * i, 4));   // it does not drift
    b.hold(100, 60000);                                        // a press stops it, and takes no photo itself
    CHECK(b.photos().size() == 13 && b.remote.mode == IDLE && b.tidy());
    b.hold(100, 300);
    CHECK(b.photos().size() == 14);
  }
  {  // it stops by itself
    Bench b;
    b.remote.plan.stopAfter = 4;
    b.hold(2300, 120000);
    CHECK(b.photos().size() == 4 && b.remote.mode == IDLE && b.tidy());
    Bench c;
    c.remote.plan.stopAfter = 1;
    c.hold(2300, 30000);
    CHECK(c.photos().size() == 1 && c.remote.mode == IDLE && c.tidy());
    Bench d;                                                   // 300 photos, 25 minutes, as the board comes
    d.hold(2300, 0);
    d.run(60);
    const uint64_t start = d.pressed.at(0).second;
    d.run(2000ull * 1000);
    const auto p = d.photos();
    CHECK(p.size() == 300 && d.remote.mode == IDLE && d.tidy());
    CHECK(p.size() == 300 && near(p[299], start + 299 * 5000ull, 4));
    Bench e;                                                   // 0: never
    e.remote.plan.stopAfter = 0;
    e.hold(2300, 0);
    e.run(60 + 2000ull * 1000);
    CHECK(e.photos().size() == 401 && e.remote.mode == EVERY);
  }
  {  // a board that was held up does not take the missed photos in a row
    Bench b;
    b.hold(2300, 1000);
    CHECK(b.photos().size() == 1);
    b.t += 23000;                                              // 23 seconds in which nothing ran
    b.run(400);
    CHECK(b.photos().size() == 2);
    b.run(4000);
    CHECK(b.photos().size() == 2);
    b.run(1000);
    CHECK(b.photos().size() == 3 && b.tidy());
    Bench c;                                                   // the same after the wait
    c.hold(700, 9000);
    c.t += 30000;
    c.run(400);
    CHECK(c.photos().size() == 1);
    c.run(1500);
    CHECK(c.photos().size() == 1);
    c.run(4500);
    CHECK(c.photos().size() == 3 && c.tidy());
  }

  // ---- no phone ----
  {
    Bench b;
    b.linked = false;
    b.hold(100, 300); b.hold(700, 15000); b.hold(2300, 20000);
    CHECK(b.got.empty() && b.remote.missed == 3 && b.remote.total == 0 && b.remote.mode == IDLE);
    b.linked = true;                                           // the phone comes: nothing that was pressed before is sent now
    b.run(60000);
    CHECK(b.got.empty());
    b.hold(100, 300);
    CHECK(b.photos().size() == 1 && b.tidy());
  }
  {  // the phone goes away while it waits: it stops, and does not go on when the phone is back
    Bench b;
    b.hold(700, 4000);
    b.linked = false; b.run(2000);
    CHECK(b.remote.mode == IDLE);
    b.linked = true; b.run(60000);
    CHECK(b.got.empty());
  }
  {  // the same while it takes one every five seconds
    Bench b;
    b.hold(2300, 11000);
    const size_t before = b.photos().size();
    CHECK(before == 3);
    b.linked = false; b.run(1000);
    b.linked = true; b.run(60000);
    CHECK(b.photos().size() == before && b.remote.mode == IDLE);
  }
  {  // the phone goes away while the key is down: no stray "key up" later, and the next press is whole
    Bench b;
    b.remote.plan.tapMs = 300;
    b.hold(100, 0);
    b.run(60);
    CHECK(b.got.size() == 1 && b.got[0].what == KEY_DOWN);
    b.linked = false; b.run(500);
    b.linked = true; b.run(5000);
    CHECK(b.got.size() == 1 && b.sentWhileGone == 0);
    b.hold(100, 1000);
    CHECK(b.got.size() == 3 && b.got[1].what == KEY_DOWN && b.got[2].what == KEY_UP);
  }

  // ---- the clock of the board runs over after 49 days ----
  for (uint64_t back : {200ull, 3000ull, 9000ull, 11500ull, 13000ull, 40000ull}) {
    Bench b(0x100000000ull - back);
    b.hold(700, 0);
    b.run(60);
    const uint64_t start = b.pressed.at(0).second;
    b.run(30000);
    const auto p = b.photos();
    CHECK(p.size() == 3 && b.tidy());
    CHECK(p.size() == 3 && near(p[0], start + 10000) && near(p[1], start + 12000) && near(p[2], start + 14000));
    Bench c(0x100000000ull - back);
    c.hold(2300, 0);
    c.run(60);
    const uint64_t first = c.pressed.at(0).second;
    c.run(60500);
    const auto q = c.photos();
    CHECK(q.size() == 13 && c.tidy());
    for (size_t i = 0; i < q.size(); i++) CHECK(near(q[i], first + 5000 * i, 4));
  }

  // ---- numbers that make no sense ----
  {
    Plan p;
    p.waitS = 0; p.shots = 0; p.gapS = 0; p.everyS = 0; p.tapMs = 5;
    p.fix();
    CHECK(p.waitS == 1 && p.shots == 1 && p.gapS == 1 && p.everyS == 1 && p.tapMs == 30);
    p.waitS = 9999; p.shots = 9999; p.gapS = 9999; p.everyS = 60000; p.tapMs = 9999;
    p.fix();
    CHECK(p.waitS == 600 && p.shots == 50 && p.gapS == 60 && p.everyS == 3600 && p.tapMs == 300);
    Plan q;
    q.fix();
    CHECK(q.waitS == 10 && q.shots == 3 && q.gapS == 2 && q.everyS == 5 && q.stopAfter == 300 && q.tapMs == 80);
    Bench b;                                                   // the fastest it can be set: one a second, key down for 0.3 s
    b.remote.plan.everyS = 1; b.remote.plan.tapMs = 300; b.remote.plan.stopAfter = 0;
    b.hold(2300, 30000);
    CHECK(b.photos().size() == 30 && b.tidy());
  }

  // ---- the light ----
  {
    Bench b;                                                   // no phone: a slow blink
    b.linked = false;
    b.run(14000);
    CHECK(b.lightEdges == 11 && b.lightOnTicks > 1700 && b.lightOnTicks < 1800);
    b.linked = true; b.forgetLight();                          // a phone, and nothing to do: dark
    b.run(5000);
    CHECK(b.lightOnTicks == 0);
    b.hold(100, 40);                                           // a photo: on for 0.15 seconds
    b.forgetLight();
    b.run(1000);
    CHECK(b.lightOnTicks >= 25 && b.lightOnTicks <= 40 && b.lightEdges == 1);
  }
  {
    Bench b;                                                   // held: on from half a second, flickers from two seconds
    b.level = true;
    b.run(480);
    CHECK(b.lightOnTicks == 0);
    b.forgetLight(); b.run(1400);
    CHECK(b.lightOnTicks > 330 && b.lightEdges == 1);
    b.forgetLight(); b.run(200); b.forgetLight(); b.run(1600);
    CHECK(b.lightEdges >= 9 && b.lightEdges <= 11);
    b.level = false; b.run(100);
    CHECK(b.remote.mode == EVERY);
  }
  {
    Bench b;                                                   // waiting: one blink a second, then fast for the last three
    b.hold(700, 0);
    b.run(60);
    const uint64_t start = b.pressed.at(0).second;
    b.forgetLight();
    b.run(start + 6950 - b.t);
    CHECK(b.lightEdges == 7 && b.lightOnTicks >= 160 && b.lightOnTicks <= 182);
    b.forgetLight();
    b.run(start + 9990 - b.t);
    CHECK(b.lightEdges >= 11 && b.lightEdges <= 13);
    b.run(200); b.forgetLight(); b.run(1500);                  // between the photos: dark
    CHECK(b.lightOnTicks == 0);
  }

  // ---- many runs with a hand that presses as it likes, checked against the second way ----
  {
    srand(20261223);
    int runs = 0, different = 0, sentGone = 0;
    size_t photos = 0, presses = 0;
    for (; runs < 400; runs++) {
      const uint64_t starts[] = {5000, 0x100000000ull - 20000, 0xFFFF0000ull, (uint64_t)rand() * 65536ull + (uint64_t)rand()};
      Bench b(starts[runs % 4]);
      Second s;
      b.remote.plan.waitS = 1 + rand() % 6; b.remote.plan.shots = 1 + rand() % 4; b.remote.plan.gapS = 1 + rand() % 3;
      b.remote.plan.everyS = 1 + rand() % 4; b.remote.plan.stopAfter = rand() % 3 ? 0 : 1 + rand() % 6;
      b.remote.plan.tapMs = 30 + rand() % 270;
      s.plan = b.remote.plan;
      b.second = &s;
      for (int move = 0; move < 30; move++) {
        const int kind = rand() % 10;
        if (kind < 4) b.hold(60 + rand() % 300, 40 + rand() % 3000);
        else if (kind < 6) b.hold(520 + rand() % 1200, 40 + rand() % 14000);
        else if (kind < 7) b.hold(2050 + rand() % 800, 40 + rand() % 20000);
        else if (kind < 8) { b.linked = !b.linked; b.run(40 + rand() % 3000); }
        else b.run(rand() % 6000);
      }
      bool same = s.got.size() == b.got.size();
      for (size_t i = 0; same && i < s.got.size(); i++) same = s.got[i].what == b.got[i].what && s.got[i].at == b.got[i].at;
      if (!same) different++;
      sentGone += b.sentWhileGone;
      photos += b.photos().size();
      presses += b.pressed.size();
    }
    CHECK(runs == 400 && different == 0);
    CHECK(sentGone == 0);
    CHECK(photos > 1000 && presses > 5000);
    printf("many runs: %d runs, %zu presses, %zu photos, %d runs came out different\n", runs, presses, photos, different);
  }

  if (failed) { printf("shot: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("shot: all %d checks passed\n", checks);
  return 0;
}
