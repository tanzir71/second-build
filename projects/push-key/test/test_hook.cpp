// Checks on a computer what Push Key accepts over USB, and what it does when a message does not get through.
//   g++ -std=c++17 test_hook.cpp -o test_hook && ./test_hook
#include <cstdio>
#include <string>
#include <vector>

#include "../firmware/push_key/hook_logic.h"

using namespace hook;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

int main() {
  for (const char *good : {"https://ntfy.sh/my-topic-8fj2k", "http://192.168.1.20:8123/api/webhook/door", "https://example.org", "http://homeassistant.local:8123/api/webhook/abc?x=1&y=2",
                           "https://example.org/a/b#c", "https://maker.example/trigger/bell/with/key/k_1-2", "https://example.org/path@with-at"})
    CHECK(urlOk(good));
  for (const char *bad : {"", "example.org", "ftp://example.org/x", "https://", "http:///path", "https://user:pw@example.org/x", "https://user@example.org", "https://exa mple.org",
                          "javascript:alert(1)", "https://example.org/\"x", "https://example.org/\tx", "file:///etc/passwd", "HTTPS://EXAMPLE.ORG"})
    CHECK(!urlOk(bad));
  CHECK(urlOk((std::string("https://e.org/") + std::string(MAX_URL - 14, 'a')).c_str()));
  CHECK(!urlOk((std::string("https://e.org/") + std::string(MAX_URL - 13, 'a')).c_str()));

  int slot = -1;
  Action a{};
  CHECK(parseSet("1 https://ntfy.sh/my-topic Dinner is ready", slot, a) && slot == 0 && std::string(a.url) == "https://ntfy.sh/my-topic" && std::string(a.text) == "Dinner is ready");
  CHECK(parseSet("3 http://192.168.1.20/on", slot, a) && slot == 2 && std::string(a.url) == "http://192.168.1.20/on" && a.text[0] == 0);
  CHECK(parseSet("2   https://example.org/x    two  spaces   ", slot, a) && slot == 1 && std::string(a.text) == "two  spaces");
  CHECK(parseSet("1 https://ntfy.sh/t \xe0\xa6\x96\xe0\xa6\xbe\xe0\xa6\xac\xe0\xa6\xbe\xe0\xa6\xb0", slot, a) && std::string(a.text).size() == 15);   // Bangla goes through as it is
  // what it refuses leaves the old values alone
  slot = 7;
  Action keep{};
  strcpy(keep.url, "https://kept.example");
  for (const char *bad : {"", "1", "1 ", "0 https://example.org", "4 https://example.org", "x https://example.org", "1https://example.org", "1 example.org hello", "1 ftp://example.org hello",
                          "12 https://example.org", "1 https://u:p@example.org hi"}) {
    Action b = keep;
    CHECK(!parseSet(bad, slot, b) && slot == 7 && std::string(b.url) == "https://kept.example");
  }
  CHECK(parseSet(("1 https://e.org " + std::string(MAX_TEXT, 'x')).c_str(), slot, a) && strlen(a.text) == (size_t)MAX_TEXT);
  CHECK(!parseSet(("1 https://e.org " + std::string(MAX_TEXT + 1, 'x')).c_str(), slot, a));
  CHECK(!parseSet("1 https://e.org a\x01" "b", slot, a));

  CHECK(goodAnswer(200) && goodAnswer(204) && goodAnswer(299) && !goodAnswer(301) && !goodAnswer(404) && !goodAnswer(500) && !goodAnswer(-1) && !goodAnswer(0) && !goodAnswer(199));

  {  // a press that goes through at once
    Outbox o;
    CHECK(o.due(100) == -1 && o.add(0, 100) && o.due(100) == 0);
    CHECK(o.done(true, 101) && o.count == 0 && o.sent == 1 && o.lost == 0 && o.due(200) == -1);
  }
  {  // one that fails: tried again after 5, 20 and 60 seconds, then given up. Four tries in all
    Outbox o;
    o.add(2, 1000);
    std::vector<uint32_t> tries;
    for (uint32_t t = 1000; t < 1300; t++) {
      if (o.due(t) < 0) continue;
      tries.push_back(t);
      o.done(false, t);
    }
    CHECK((tries == std::vector<uint32_t>{1000, 1005, 1025, 1085}));
    CHECK(o.count == 0 && o.sent == 0 && o.lost == 1);
  }
  {  // it gets through on the third try
    Outbox o;
    o.add(1, 50);
    CHECK(!o.done(false, 50) && o.due(54) == -1 && o.due(55) == 1);
    CHECK(!o.done(false, 55) && o.due(74) == -1 && o.due(75) == 1);
    CHECK(o.done(true, 76) && o.sent == 1 && o.lost == 0);
  }
  {  // several presses: sent in the order they were made. The seventh is not kept
    Outbox o;
    for (int i = 0; i < WAITING; i++) CHECK(o.add(i % SLOTS, 10 + (uint32_t)i));
    CHECK(!o.add(0, 20) && o.count == WAITING);
    CHECK(!o.add(-1, 20) && !o.add(SLOTS, 20));
    std::vector<int> order;
    for (uint32_t t = 20; t < 40 && o.count; t++) { const int s = o.due(t); if (s >= 0) { order.push_back(s); o.done(true, t); } }
    CHECK((order == std::vector<int>{0, 1, 2, 0, 1, 2}) && o.sent == 6);
  }
  {  // a failed one holds the ones behind it back, so the order stays. They go out when it is done
    Outbox o;
    o.add(0, 100); o.add(1, 100);
    o.done(false, 100);
    CHECK(o.due(103) == -1 && o.due(105) == 0);
    o.done(true, 105);
    CHECK(o.due(105) == 1 && o.done(true, 106) && o.sent == 2);
  }
  {  // the clock running over changes nothing
    Outbox o;
    const uint32_t start = 0xFFFFFFFFu - 3;
    o.add(0, start);
    CHECK(o.due(start) == 0 && !o.done(false, start));
    CHECK(o.due(start + 4) == -1 && o.due(start + 5) == 0 && o.done(true, start + 5));
  }
  if (failed) { printf("hook: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("hook: all %d checks passed\n", checks);
  return 0;
}
