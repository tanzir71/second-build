// Checks the rules of Site Watch on a computer.
//   g++ -std=c++17 test_sites.cpp -o test_sites && ./test_sites
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../firmware/site_watch/site_logic.h"

using namespace sites;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

static const uint32_t T0 = 1798000000;

int main() {
  // addresses
  CHECK(urlOk("https://example.org"));
  CHECK(urlOk("http://192.168.1.10:8080/health?x=1"));
  CHECK(urlOk("https://example.org/a/b#c"));
  CHECK(!urlOk("example.org"));
  CHECK(!urlOk("ftp://example.org"));
  CHECK(!urlOk("https://"));
  CHECK(!urlOk("https:///path"));
  CHECK(!urlOk("https://exa mple.org"));
  CHECK(!urlOk("https://user:secret@example.org"));
  CHECK(!urlOk("https://example.org/\"x"));
  CHECK(!urlOk("https://example.org/\nx"));
  CHECK(!urlOk((std::string("https://example.org/") + std::string(MAX_URL, 'a')).c_str()));
  CHECK(urlOk((std::string("https://e.org/") + std::string(MAX_URL - 14, 'a')).c_str()));
  // names
  CHECK(nameOk("My shop"));
  CHECK(nameOk("\xe0\xa6\xa6\xe0\xa7\x8b\xe0\xa6\x95\xe0\xa6\xbe\xe0\xa6\xa8"));   // a Bangla word
  CHECK(!nameOk(""));
  CHECK(!nameOk("a\tb"));
  CHECK(!nameOk("say \"hi\""));
  CHECK(!nameOk(std::string(MAX_NAME + 1, 'n').c_str()));
  // answers
  CHECK(goodAnswer(200) && goodAnswer(204) && goodAnswer(301) && goodAnswer(399));
  CHECK(!goodAnswer(400) && !goodAnswer(404) && !goodAnswer(500) && !goodAnswer(503));
  CHECK(!goodAnswer(-1) && !goodAnswer(-11) && !goodAnswer(0) && !goodAnswer(199));

  {  // the list: add, save, read back, remove
    List l;
    CHECK(l.add("Shop", "https://shop.example"));
    CHECK(l.add("Blog", "http://blog.example/feed"));
    CHECK(!l.add("", "https://x.example"));
    CHECK(!l.add("Bad", "x.example"));
    CHECK(l.count == 2);
    char text[1024];
    const size_t n = l.write(text, sizeof text);
    CHECK(n == strlen(text) && std::string(text) == "Shop\thttps://shop.example\nBlog\thttp://blog.example/feed\n");
    List back;
    back.read(text);
    CHECK(back.count == 2 && !strcmp(back.site[1].name, "Blog") && !strcmp(back.site[1].url, "http://blog.example/feed"));
    back.read("rubbish with no tab\nOk\thttps://ok.example\n\tno name\nBad\tnot an address\nLast\thttp://last.example");
    CHECK(back.count == 2 && !strcmp(back.site[0].name, "Ok") && !strcmp(back.site[1].url, "http://last.example"));
    back.read("");
    CHECK(back.count == 0);
    CHECK(!l.remove(2) && !l.remove(-1));
    CHECK(l.remove(0) && l.count == 1 && !strcmp(l.site[0].name, "Blog"));
    for (int i = 0; i < MAX_SITES + 2; i++) l.add("More", "https://more.example");
    CHECK(l.count == MAX_SITES);
    char small[40];
    CHECK(l.write(small, sizeof small) == strlen(small) && strlen(small) < sizeof small);
    List full;
    char big[2048];
    l.write(big, sizeof big);
    full.read(big);
    CHECK(full.count == MAX_SITES);
  }
  {  // taking an address off the list takes its outages with it
    downlog::Log log;
    for (uint32_t i = 0; i < 9; i++) { downlog::Ended e = {i * 100, i * 100 + 60, i % 3}; log.ended(e, i * 100 + 60, T0 + i * 100); }
    downlog::Ended w0 = {5000, 5100, 1}, w1 = {5200, 5300, 2};
    log.ended(w0, 5100, 0);
    log.ended(w1, 5300, 0);
    forget(log, 1);
    CHECK(log.count == 6 && log.waiting == 1);
    bool right = true;
    for (int k = 0; k < log.count; k++) right &= log.list[k].what <= 1;
    CHECK(right);
    CHECK(log.list[0].what == 0 && log.list[1].what == 1 && log.wait[0].what == 1);
    forget(log, 7);
    CHECK(log.count == 6 && log.waiting == 1);
  }
  {  // three addresses, one of them down for ten minutes
    downlog::Track t[3]; downlog::Log log; downlog::Ended e;
    for (uint32_t up = 0; up <= 1800; up += 60)
      for (uint32_t i = 0; i < 3; i++) {
        const int code = i == 1 && up >= 300 && up < 900 ? (up < 600 ? -1 : 503) : 200;
        if (t[i].check(goodAnswer(code), up, i, e)) log.ended(e, up, T0 + up);
      }
    CHECK(log.count == 1 && log.list[0].what == 1);
    CHECK(log.list[0].from == T0 + 300 && log.list[0].to == T0 + 900);
    CHECK(!t[0].down && !t[1].down && !t[2].down);
  }
  if (failed) { printf("sites: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("sites: all %d checks passed\n", checks);
  return 0;
}
