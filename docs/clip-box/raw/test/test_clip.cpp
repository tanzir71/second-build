// Checks on a computer what Clip Box keeps, and that a browser gets back exactly what was put in.
//   g++ -std=c++17 test_clip.cpp -o test_clip && ./test_clip
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../firmware/clip_box/clip_logic.h"

using namespace clip;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

static std::string cleaned(const std::string &in) { static char out[MAX_BYTES + 1]; const size_t n = clean(in.data(), in.size(), out); return std::string(out, n); }
static bool properUtf8(const std::string &s) {
  for (size_t i = 0; i < s.size();) { const int n = charLength((const uint8_t *)s.data() + i, s.size() - i); if (!n) return false; i += (size_t)n; }
  return true;
}
// Reads a JSON string the way a browser does. Enough of JSON for what jsonText writes.
static bool readJson(const std::string &j, std::string &out) {
  out.clear();
  if (j.size() < 2 || j.front() != '"' || j.back() != '"') return false;
  for (size_t i = 1; i + 1 < j.size(); i++) {
    const unsigned char c = (unsigned char)j[i];
    if (c < 0x20 || c == '"') return false;                 // these may not stand bare inside a JSON string
    if (c != '\\') { out += (char)c; continue; }
    if (++i + 1 >= j.size()) return false;
    switch (j[i]) {
      case 'n': out += '\n'; break;
      case 't': out += '\t'; break;
      case '"': out += '"'; break;
      case '\\': out += '\\'; break;
      case 'u': { if (i + 5 >= j.size()) return false; out += (char)strtol(j.substr(i + 1, 4).c_str(), nullptr, 16); i += 4; break; }
      default: return false;
    }
  }
  return true;
}
static Box box;      // large, so not on the stack

int main() {
  const std::string bangla = "\xe0\xa6\xa8\xe0\xa6\xae\xe0\xa6\xb8\xe0\xa7\x8d\xe0\xa6\x95\xe0\xa6\xbe\xe0\xa6\xb0";   // নমস্কার
  CHECK(cleaned("hello") == "hello" && cleaned(bangla) == bangla && cleaned("a\nb\tc") == "a\nb\tc");
  CHECK(cleaned("  keep the front\n\n \t") == "  keep the front");
  CHECK(cleaned("") == "" && cleaned(" \n\t ") == "");
  CHECK(cleaned(std::string("a\0b\x01" "c\x7f" "d\re", 9)) == "abcde");                  // zero bytes and control characters go
  CHECK(cleaned("\xf0\x9f\x98\x80 ok") == "\xf0\x9f\x98\x80 ok");                        // a smiley is four bytes
  // broken UTF-8 becomes question marks, byte by byte, and what follows survives
  CHECK(cleaned("a\xff" "b") == "a?b" && cleaned("\xe0\xa6") == "??" && cleaned("\x80x") == "?x" && cleaned("\xc0\xaf") == "??");
  CHECK(cleaned("\xed\xa0\x80") == "???" && cleaned("\xf4\x90\x80\x80") == "????" && cleaned("\xe0\x80\x80") == "???");
  // too long: cut between characters. 2000 bytes hold 666 Bangla letters of 3 bytes, and 2 bytes stay free
  std::string many;
  for (int i = 0; i < 700; i++) many += "\xe0\xa6\x95";
  CHECK(cleaned(many).size() == 1998 && properUtf8(cleaned(many)));
  CHECK(cleaned(std::string(5000, 'x')).size() == (size_t)MAX_BYTES);
  CHECK(cleaned(std::string(1999, 'x') + "\xe0\xa6\x95").size() == 1999);
  CHECK(cleaned(std::string(3000, '\xff')).size() == (size_t)MAX_BYTES);
  // whatever comes in, proper UTF-8 of at most 2000 bytes comes out
  srand(11);
  bool allGood = true;
  for (int i = 0; i < 20000; i++) {
    std::string junk((size_t)(rand() % 2600), 0);
    for (auto &c : junk) c = (char)(rand() % 4 ? rand() % 128 : rand());
    const std::string out = cleaned(junk);
    if (out.size() > (size_t)MAX_BYTES || !properUtf8(out) || out.find('\0') != std::string::npos) allGood = false;
  }
  CHECK(allGood);

  static char j[MAX_BYTES * 6 + 4];
  std::string back;
  CHECK(jsonText("plain", j, sizeof j) == 7 && std::string(j) == "\"plain\"");
  CHECK(std::string(j, jsonText("say \"hi\" \\ there", j, sizeof j)) == "\"say \\\"hi\\\" \\\\ there\"");
  CHECK(std::string(j, jsonText("a\nb\tc", j, sizeof j)) == "\"a\\nb\\tc\"");
  // nothing that a web page could take for a tag leaves the board as it is
  const size_t n = jsonText("</script><img src=x onerror=alert(1)>&amp;", j, sizeof j);
  CHECK(n && !strchr(j, '<') && !strchr(j, '>') && !strchr(j, '&') && readJson(std::string(j, n), back) && back == "</script><img src=x onerror=alert(1)>&amp;");
  // what goes in comes back: plain text, Bangla, quotes, the worst case of 2000 signs that each need six bytes
  for (const std::string &text : {std::string("https://example.org/a?b=1&c=2"), bangla, std::string("C:\\Users\\me \"quoted\"\n\ttab"), std::string(MAX_BYTES, '<'), many.substr(0, 1998)}) {
    const std::string in = cleaned(text);
    const size_t len = jsonText(in.c_str(), j, sizeof j);
    CHECK(len > 0 && len < sizeof j && readJson(std::string(j, len), back) && back == in);
  }
  bool roundTrip = true;
  for (int i = 0; i < 5000; i++) {
    std::string junk((size_t)(rand() % 300), 0);
    for (auto &c : junk) c = (char)(rand() % 128);
    const std::string in = cleaned(junk);
    const size_t len = jsonText(in.c_str(), j, sizeof j);
    if (!len || !readJson(std::string(j, len), back) || back != in) roundTrip = false;
  }
  CHECK(roundTrip);
  // too little room: it says so and writes no half text
  char small[16];
  CHECK(jsonText("0123456789", small, sizeof small) == 0 && jsonText("0123", small, sizeof small) == 6 && jsonText("x", small, 2) == 0);

  // the box: newest first, six at most, the oldest falls out
  CHECK(!box.put("", 0, 1) && !box.put(" \n ", 3, 1) && box.count == 0);
  for (int i = 1; i <= 6; i++) { const std::string t = "text " + std::to_string(i); CHECK(box.put(t.data(), t.size(), (uint32_t)(10 * i))); }
  CHECK(box.count == 6 && std::string(box.clips[0].text) == "text 6" && std::string(box.clips[5].text) == "text 1" && box.clips[0].at == 60);
  CHECK(box.put("text 7", 6, 70) && box.count == 6 && std::string(box.clips[0].text) == "text 7" && std::string(box.clips[5].text) == "text 2");
  // the same text again moves to the top and is not kept twice
  CHECK(box.put("text 4", 6, 80) && box.count == 6 && std::string(box.clips[0].text) == "text 4" && box.clips[0].at == 80);
  CHECK(std::string(box.clips[1].text) == "text 7" && std::string(box.clips[2].text) == "text 6" && std::string(box.clips[3].text) == "text 5" && std::string(box.clips[4].text) == "text 3" && std::string(box.clips[5].text) == "text 2");
  CHECK(box.put("text 4  \n", 9, 90) && box.count == 6 && box.clips[0].at == 90 && std::string(box.clips[1].text) == "text 7");
  // removing: the others close up, and the removed text is wiped
  CHECK(!box.remove(-1) && !box.remove(6) && box.remove(1) && box.count == 5 && std::string(box.clips[1].text) == "text 6" && box.clips[5].text[0] == 0 && box.clips[5].text[3] == 0);
  CHECK(box.remove(4) && box.count == 4 && std::string(box.clips[3].text) == "text 3");
  box.clear();
  CHECK(box.count == 0 && box.clips[0].text[0] == 0 && box.clips[0].text[5] == 0 && !box.remove(0));
  if (failed) { printf("clip: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("clip: all %d checks passed\n", checks);
  return 0;
}
