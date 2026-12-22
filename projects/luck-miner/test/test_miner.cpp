// Checks of the rules of Luck Miner on a computer:  g++ -std=c++17 test_miner.cpp -o t && ./t
#include <stdio.h>
#include <string>
#include "../firmware/luck_miner/miner_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static std::string hexOf(const uint8_t *p, size_t n) { std::string s(n * 2, '0'); char b[3]; for (size_t i = 0; i < n; i++) { miner::hex(p + i, 1, b); s[i * 2] = b[0]; s[i * 2 + 1] = b[1]; } return s; }
static std::string hashOf(const char *text) { uint8_t out[32]; miner::sha256((const uint8_t *)text, strlen(text), out); return hexOf(out, 32); }
static std::string backwards(const uint8_t *p, size_t n) { uint8_t r[64]; for (size_t i = 0; i < n; i++) r[i] = p[n - 1 - i]; return hexOf(r, n); }
static uint32_t seed = 12345;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }

int main() {
  using namespace miner;
  // the hash, against the examples of the standard
  CHECK(hashOf("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(hashOf("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(hashOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  {  // fed in pieces of every size, it gives the same answer
    uint8_t data[300], whole[32], parts[32];
    for (size_t i = 0; i < sizeof data; i++) data[i] = (uint8_t)rnd();
    sha256(data, sizeof data, whole);
    for (size_t step = 1; step < 130; step++) {
      Sha h;
      for (size_t at = 0; at < sizeof data; at += step) h.add(data + at, at + step > sizeof data ? sizeof data - at : step);
      h.end(parts);
      CHECK(!memcmp(whole, parts, 32));
    }
  }

  // the first block of Bitcoin, and block 125552
  {
    uint8_t h[80], out[32], slow[32];
    Work w;
    CHECK(unhex("0100000000000000000000000000000000000000000000000000000000000000000000003ba3edfd7a7b12b27ac72c3e67768f617fc81bc3888a51323a9fb8aa4b1e5e4a29ab5f49ffff001d1dac2b7c", 80, h));
    twice(h, 80, slow);
    CHECK(backwards(slow, 32) == "000000000019d6689c085ae165831e934ff763ae46a2a6c172b3f1b60a8ce26f");
    prepare(h, w);
    CHECK(tryNonce(w, 0x7c2bac1d, out));
    CHECK(!memcmp(out, slow, 32));
    CHECK(difficultyOf(out) > 2536 && difficultyOf(out) < 2537);
    CHECK(!tryNonce(w, 0x7c2bac1e, out));
    const uint8_t bits[4] = {0x1d, 0x00, 0xff, 0xff};
    CHECK(networkDifficulty(bits) == 1.0);
    const uint8_t later[4] = {0x1b, 0x04, 0x04, 0xcb};             // the example on the Bitcoin wiki
    CHECK(fabs(networkDifficulty(later) - 16307.420938523983) < 1e-6);
    CHECK(fabs(secondsPerBlock(1, 4294967296.0) - 1) < 1e-12 && secondsPerBlock(5, 0) == 0);

    CHECK(unhex("0100000081cd02ab7e569e8bcd9317e2fe99f2de44d49ab2b8851ba4a308000000000000e320b6c2fffc8d750423db8b1eb942ae710e951ed797f7affc8892b0f1fc122bc7f5d74df2b9441a42a14695", 80, h));
    twice(h, 80, slow);
    CHECK(backwards(slow, 32) == "00000000000000001e8d6829a8a21adc5d38d0a473b144b6765798e61f98bd1d");
    prepare(h, w);
    CHECK(tryNonce(w, 0x9546a142, out) && !memcmp(out, slow, 32));
    // the quick way and the slow way agree on every nonce, whether it is a hit or not
    int hits = 0;
    for (uint32_t n = 0; n < 300000; n++) {
      h[76] = (uint8_t)n; h[77] = (uint8_t)(n >> 8); h[78] = (uint8_t)(n >> 16); h[79] = (uint8_t)(n >> 24);
      const bool hit = tryNonce(w, n, out);
      if (hit || n % 997 == 0) {
        twice(h, 80, slow);
        if (hit != (slow[31] == 0 && slow[30] == 0) || (hit && memcmp(out, slow, 32))) { CHECK(false); break; }
      }
      hits += hit;
    }
    CHECK(hits >= 1 && hits < 20);                                  // about one in 65,536
  }

  // the pool's lines
  Doc d;
  Pool pool;
  Job job;
  {
    const char *sub = "{\"id\":1,\"result\":[[[\"mining.set_difficulty\",\"b4b6693b72a50c7116db18d6497cac52\"],[\"mining.notify\",\"ae6812eb4cd7735a302a8a9dd95cf71f\"]],\"08000002\",4],\"error\":null}";
    CHECK(d.read(sub, strlen(sub)) && readSubscribe(d, pool));
    CHECK(pool.extra1Len == 4 && pool.extra2Len == 4 && hexOf(pool.extra1, 4) == "08000002");
    const char *dif = "{\"id\":null,\"method\":\"mining.set_difficulty\",\"params\":[0.0002]}";
    CHECK(d.read(dif, strlen(dif)) && d.is(d.find(0, "method"), "mining.set_difficulty") && readDifficulty(d, pool) && pool.difficulty == 0.0002);
    const char *bad = "{\"id\":null,\"method\":\"mining.set_difficulty\",\"params\":[-3]}";
    CHECK(d.read(bad, strlen(bad)) && !readDifficulty(d, pool) && pool.difficulty == 0.0002);
    // the example job and its answer from the first description of the Stratum protocol
    const char *note = "{\"params\":[\"bf\",\"4d16b6f85af6e2198f44ae2a6de67f78487ae5611b77c6c0440b921e00000000\","
                       "\"01000000010000000000000000000000000000000000000000000000000000000000000000ffffffff20020862062f503253482f04b8864e5008\","
                       "\"072f736c7573682f000000000100f2052a010000001976a914d23fcdf86f7e756a64a7a9688ef9903327048ed988ac00000000\",[],"
                       "\"00000002\",\"1c2ac4af\",\"504e86b9\",false],\"id\":null,\"method\":\"mining.notify\"}";
    CHECK(d.read(note, strlen(note)) && d.is(d.find(0, "method"), "mining.notify") && readNotify(d, job));
    CHECK(!strcmp(job.id, "bf") && job.branches == 0 && !job.clean && !strcmp(job.timeHex, "504e86b9") && job.beforeLen == 58 && job.afterLen == 51);
    uint8_t h[80], out[32];
    const uint8_t extra2[4] = {0, 0, 0, 1};
    CHECK(unhex("504e86ed", 4, job.time));
    header(job, pool, extra2, h);
    CHECK(hexOf(h, 4) == "02000000" && hexOf(h + 68, 8) == "ed864e50afc42a1c" && hexOf(h + 4, 4) == "f8b6164d" && hexOf(h + 32, 4) == "00000000");
    Work w;
    prepare(h, w);
    const bool hit = tryNonce(w, 0xb2957c02, out);
    CHECK(hit && difficultyOf(out) >= 1);
    if (hit) printf("the Stratum example: a share of difficulty %.1f\n", difficultyOf(out));
    uint8_t net[4];
    unhex("1c2ac4af", 4, net);
    CHECK(networkDifficulty(net) > 5.9 && networkDifficulty(net) < 6.1);   // that job was for a test network
  }
  {  // a job with a tree: the root is folded with each branch in turn
    std::string note = "{\"id\":null,\"method\":\"mining.notify\",\"params\":[\"7f3a\",\"" + std::string(64, 'a') + "\",\"0102\",\"0304\",[\"" + std::string(64, '1') + "\",\"" + std::string(64, '2') + "\"],\"20000000\",\"17034219\",\"6589a0b1\",true]}";
    CHECK(d.read(note.c_str(), note.size()) && readNotify(d, job) && job.branches == 2 && job.clean && !strcmp(job.id, "7f3a"));
    Pool p;
    p.extra1Len = 2; p.extra1[0] = 0xaa; p.extra1[1] = 0xbb; p.extra2Len = 3;
    const uint8_t e2[3] = {9, 8, 7};
    uint8_t h[80], root[32], pair[64];
    header(job, p, e2, h);
    const uint8_t coin[] = {1, 2, 0xaa, 0xbb, 9, 8, 7, 3, 4};
    twice(coin, sizeof coin, root);
    for (int i = 0; i < 2; i++) { memcpy(pair, root, 32); memset(pair + 32, i ? 0x22 : 0x11, 32); twice(pair, 64, root); }
    CHECK(!memcmp(h + 36, root, 32) && hexOf(h, 4) == "00000020" && hexOf(h + 68, 12) == "b1a08965194203170000" "0000");
    CHECK(networkDifficulty(job.bits) > 1e13);
  }
  // lines that must be refused
  const char *refuse[] = {"", "[]", "{", "{\"params\":[", "{\"a\":\"b}", "{\"params\":[1,2,3]}", "{\"method\":\"mining.notify\",\"params\":[\"id\",\"zz\"]}", "nonsense", "{\"a\":1]", "{\"a\"}}"};
  for (const char *r : refuse) { const bool ok = d.read(r, strlen(r)) && readNotify(d, job); CHECK(!ok); }
  {
    std::string big = "{\"params\":[\"a\",\"" + std::string(64, '0') + "\",\"" + std::string(MAX_COINBASE * 2 + 2, '0') + "\",\"00\",[],\"20000000\",\"17034219\",\"6589a0b1\",true]}";
    CHECK(d.read(big.c_str(), big.size()) && !readNotify(d, job));    // the coinbase is too long for this board
    std::string odd = "{\"params\":[\"a\",\"" + std::string(64, '0') + "\",\"0\",\"00\",[],\"20000000\",\"17034219\",\"6589a0b1\",true]}";
    CHECK(d.read(odd.c_str(), odd.size()) && !readNotify(d, job));
    std::string quote = "{\"params\":[\"a\\\"b\",\"" + std::string(64, '0') + "\",\"00\",\"00\",[],\"20000000\",\"17034219\",\"6589a0b1\",true]}";
    CHECK(d.read(quote.c_str(), quote.size()) && !readNotify(d, job)); // a job name that could break our own line
    std::string many = "{\"a\":[";
    for (int i = 0; i < MAX_TOKENS; i++) many += "1,";
    many += "1]}";
    CHECK(!d.read(many.c_str(), many.size()));
  }
  {  // noise must never crash the reader, and a damaged job is read or refused, nothing else
    const std::string good = "{\"id\":null,\"method\":\"mining.notify\",\"params\":[\"7f3a\",\"" + std::string(64, 'a') + "\",\"0102\",\"0304\",[\"" + std::string(64, '1') + "\"],\"20000000\",\"17034219\",\"6589a0b1\",true]}";
    int read = 0;
    for (int i = 0; i < 200000; i++) {
      std::string s = good;
      const int changes = 1 + rnd() % 4;
      for (int c = 0; c < changes; c++) {
        const size_t at = rnd() % s.size();
        const uint32_t how = rnd() % 4;
        if (how == 0) s[at] = (char)(rnd() & 0x7f);
        else if (how == 1) s.erase(at, 1 + rnd() % 5);
        else if (how == 2) s.insert(at, 1, "{}[]\",:\\"[rnd() % 8]);
        else s.resize(at);
        if (s.empty()) s = "{";
      }
      if (d.read(s.c_str(), s.size()) && readNotify(d, job)) { read++; if (strlen(job.id) > 63 || job.branches > MAX_BRANCHES) { CHECK(false); break; } }
      readSubscribe(d, pool);
      readDifficulty(d, pool);
    }
    CHECK(read > 100);
    char junk[200];
    for (int i = 0; i < 200000; i++) {
      const size_t n = rnd() % sizeof junk;
      for (size_t k = 0; k < n; k++) junk[k] = "{}[]\",:\\ 1atn"[rnd() % 14];
      if (d.read(junk, n)) { d.find(0, "params"); d.item(d.find(0, "params"), 3); }
    }
    checks++;
  }

  // Bitcoin addresses: the check digits catch a typing mistake
  const char *fine[] = {"1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa", "3J98t1WpEZ73CNmQviecrnyiWrnqRhWNLy", "bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t4", "BC1QW508D6QEJXTDG4Y5R3ZARVARY0C5XW7KV8F3T4",
                        "bc1qrp33g0q5c5txsp9arysrx4k6zdkfs4nce4xj0gdcccefvpysxf3qccfmv3", "bc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqzk5jj0"};
  for (const char *a : fine) CHECK(addressOk(a));
  const char *wrong[] = {"", "1", "hello", "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNb", "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfN", "3J98t1WpEZ73CNmQviecrnyiWrnqRhWNLz", "bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t5",
                         "bc1Qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t4", "tb1qw508d6qejxtdg4y5r3zarvary0c5xw7kxpjzsx", "bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kemeawh",
                         "bc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqh2y7hd", "bc1", "bc1qqqqqqq", "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa "};
  for (const char *a : wrong) CHECK(!addressOk(a));
  CHECK(!addressOk(nullptr));
  {  // one letter changed, anywhere, is always caught
    const std::string a = "bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t4", b = "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa";
    int slipped = 0;
    for (size_t i = 3; i < a.size(); i++) for (const char *c = "qpzry9x8gf2tvdw0s3jn54khce6mua7l"; *c; c++) { std::string x = a; if (x[i] == *c) continue; x[i] = *c; slipped += addressOk(x.c_str()); }
    for (size_t i = 1; i < b.size(); i++) for (const char *c = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"; *c; c++) { std::string x = b; if (x[i] == *c) continue; x[i] = *c; slipped += addressOk(x.c_str()); }
    CHECK(slipped == 0);
  }

  if (failed) { printf("miner: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("miner: all %d checks passed\n", checks);
  return 0;
}
