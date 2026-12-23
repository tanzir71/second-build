// Checks of the rules of Login Key on a computer:  g++ -std=c++17 test_key.cpp -o t && ./t
// The board is pretended here: its flash (with power cuts in the middle of a write), its button and its USB.
// The two steps of curve arithmetic are stand-ins in this file. test_site.py does them for real.
#include <stdio.h>
#include <string>
#include <vector>
#include "../firmware/login_key/key_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 11;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace key;
typedef std::vector<uint8_t> Bytes;

static std::string hex(const uint8_t* p, size_t n) {
  std::string s;
  char two[3];
  for (size_t i = 0; i < n; i++) { snprintf(two, sizeof two, "%02x", p[i]); s += two; }
  return s;
}
static std::string shaHex(const std::string& text) {
  uint8_t out[32];
  sha256((const uint8_t*)text.data(), text.size(), out);
  return hex(out, 32);
}
static std::string hmacHex(const Bytes& k, const std::string& text) {
  Hmac h;
  uint8_t out[32];
  h.init(k.data(), k.size());
  h.update((const uint8_t*)text.data(), text.size());
  h.finish(out);
  return hex(out, 32);
}

// Walks through DER and says whether every length inside adds up.
static bool derFine(const uint8_t* p, size_t n) {
  size_t at = 0;
  while (at < n) {
    if (n - at < 2) return false;
    uint8_t tag = p[at++];
    size_t len = p[at++];
    if (len & 0x80) {
      int more = len & 0x7F;
      if (more < 1 || more > 2 || n - at < (size_t)more) return false;
      len = 0;
      for (int i = 0; i < more; i++) len = (len << 8) | p[at++];
      if (len < 128) return false;                            // the long form where the short one fits is not DER
    }
    if (len > n - at) return false;
    if ((tag == 0x30 || tag == 0x31) && !derFine(p + at, len)) return false;
    at += len;
  }
  return at == n;
}

// ---------------------------------------------------------------- a pretend board
struct Fake {
  uint8_t flash[3 * SECTOR];
  long ops = 0, cutAt = -1;
  bool off = false;                    // the power is gone: nothing is written any more
  int erases[3] = {0, 0, 0}, raised = 0, unaligned = 0;
  bool failSign = false, failKey = false;
  std::vector<Bytes> sent;

  Fake() { memset(flash, 0xFF, sizeof flash); }

  bool publicKey(const uint8_t priv[32], uint8_t pub[65]) {
    if (failKey) return false;
    Sha256 h;
    pub[0] = 0x04;
    h.init(); h.update((const uint8_t*)"x", 1); h.update(priv, 32); h.finish(pub + 1);
    h.init(); h.update((const uint8_t*)"y", 1); h.update(priv, 32); h.finish(pub + 33);
    return true;
  }
  bool sign(const uint8_t priv[32], const uint8_t hash[32], uint8_t r[32], uint8_t s[32]) {
    if (failSign) return false;
    Sha256 h;
    h.init(); h.update((const uint8_t*)"r", 1); h.update(priv, 32); h.update(hash, 32); h.finish(r);
    h.init(); h.update((const uint8_t*)"s", 1); h.update(priv, 32); h.update(hash, 32); h.finish(s);
    return true;
  }
  void random(uint8_t* to, size_t n) { for (size_t i = 0; i < n; i++) to[i] = (uint8_t)rnd(); }
  void flashRead(uint32_t at, uint8_t* to, size_t n) { memcpy(to, flash + at, n); }
  void flashErase(uint32_t block) {
    if (off) return;
    if (++ops == cutAt) {                                     // the power goes in the middle: some bits are back to 1, some are not
      for (uint32_t i = 0; i < SECTOR; i++) flash[block * SECTOR + i] |= (uint8_t)rnd();
      off = true;
      return;
    }
    memset(flash + block * SECTOR, 0xFF, SECTOR);
    erases[block]++;
  }
  void flashWrite(uint32_t at, const uint8_t* page) {
    if (off) return;
    if (at % PAGE) unaligned++;
    bool cut = ++ops == cutAt;
    for (uint32_t i = 0; i < PAGE; i++) {
      if (page[i] & ~flash[at + i]) raised++;                 // flash can only take bits from 1 to 0
      uint8_t clear = flash[at + i] & (uint8_t)~page[i];
      if (cut) clear &= (uint8_t)rnd();                       // only some of them made it
      flash[at + i] &= (uint8_t)~clear;
    }
    if (cut) off = true;
  }
  void send(const uint8_t* report) { sent.push_back(Bytes(report, report + REPORT)); }
};

struct Answer { uint32_t channel = 0; uint8_t cmd = 0; Bytes data; int packets = 0; bool wellFormed = false; };

struct Bench {
  Fake hw;
  Key<Fake>* key;
  uint32_t now = 1000;
  Bench() { key = new Key<Fake>(hw); key->begin(); }
  ~Bench() { delete key; }
  void reboot() { delete key; key = new Key<Fake>(hw); key->begin(); }

  static Bytes first(uint32_t ch, uint8_t cmd, const Bytes& d, size_t claim) {
    Bytes p(REPORT, 0);
    p[0] = ch >> 24; p[1] = ch >> 16; p[2] = ch >> 8; p[3] = ch; p[4] = cmd; p[5] = claim >> 8; p[6] = claim;
    for (size_t i = 0; i < 57 && i < d.size(); i++) p[7 + i] = d[i];
    return p;
  }
  static Bytes next(uint32_t ch, uint8_t seq, const Bytes& d, size_t from) {
    Bytes p(REPORT, 0);
    p[0] = ch >> 24; p[1] = ch >> 16; p[2] = ch >> 8; p[3] = ch; p[4] = seq;
    for (size_t i = 0; i < 59 && from + i < d.size(); i++) p[5 + i] = d[from + i];
    return p;
  }
  void raw(const Bytes& p) { key->packet(p.data(), now); }

  // Puts together what the key sent, and checks its shape on the way.
  Answer take() {
    Answer a;
    a.packets = (int)hw.sent.size();
    if (hw.sent.empty()) return a;
    const Bytes& f = hw.sent[0];
    a.channel = ((uint32_t)f[0] << 24) | (f[1] << 16) | (f[2] << 8) | f[3];
    a.cmd = f[4];
    size_t length = (f[5] << 8) | f[6];
    a.wellFormed = (f[4] & 0x80) != 0;
    for (size_t i = 0; i < 57; i++) { if (a.data.size() < length) a.data.push_back(f[7 + i]); else if (f[7 + i]) a.wellFormed = false; }
    for (size_t k = 1; k < hw.sent.size(); k++) {
      const Bytes& c = hw.sent[k];
      if (memcmp(c.data(), f.data(), 4) != 0 || c[4] != k - 1 || a.data.size() >= length) a.wellFormed = false;
      for (size_t i = 0; i < 59; i++) { if (a.data.size() < length) a.data.push_back(c[5 + i]); else if (c[5 + i]) a.wellFormed = false; }
    }
    if (a.data.size() != length) a.wellFormed = false;
    hw.sent.clear();
    return a;
  }

  Answer ask(uint32_t ch, uint8_t cmd, const Bytes& d) {
    hw.sent.clear();
    raw(first(ch, cmd, d, d.size()));
    uint8_t seq = 0;
    for (size_t from = 57; from < d.size(); from += 59) raw(next(ch, seq++, d, from));
    return take();
  }
  uint32_t open() {
    Bytes nonce(8);
    for (auto& b : nonce) b = (uint8_t)rnd();
    Answer a = ask(BROADCAST, CMD_INIT, nonce);
    return ((uint32_t)a.data[8] << 24) | (a.data[9] << 16) | (a.data[10] << 8) | a.data[11];
  }
  void wait(uint32_t ms) { now += ms; key->tick(now, false); }
  void press() { key->tick(now, true); now += 50; key->tick(now, true); now += 50; key->tick(now, false); }

  // A U2F command in the long form. Gives back the data, with the two status bytes taken off into sw.
  uint16_t sw = 0;
  Bytes u2f(uint32_t ch, uint8_t ins, uint8_t p1, const Bytes& d) {
    Bytes a = {0, ins, p1, 0, 0, (uint8_t)(d.size() >> 8), (uint8_t)d.size()};
    a.insert(a.end(), d.begin(), d.end());
    a.push_back(0); a.push_back(0);
    return apdu(ch, a);
  }
  Bytes apdu(uint32_t ch, const Bytes& a) {
    Answer r = ask(ch, CMD_MSG, a);
    sw = 0;
    if (r.cmd != CMD_MSG || !r.wellFormed || r.data.size() < 2) return Bytes();
    sw = (uint16_t)((r.data[r.data.size() - 2] << 8) | r.data.back());
    r.data.resize(r.data.size() - 2);
    return r.data;
  }
};

static Bytes fill(size_t n) { Bytes b(n); for (auto& v : b) v = (uint8_t)rnd(); return b; }
static Bytes join(std::initializer_list<Bytes> parts) { Bytes b; for (auto& p : parts) b.insert(b.end(), p.begin(), p.end()); return b; }
static Bytes mac(const uint8_t* secret, uint8_t kind, const Bytes& app, const uint8_t* nonce) {
  Hmac h;
  Bytes out(32);
  h.init(secret, 32); h.update(&kind, 1); h.update(app.data(), 32); h.update(nonce, 32); h.finish(out.data());
  return out;
}
static Bytes fakeSignature(Fake& hw, const Bytes& priv, const Bytes& signedBytes) {
  uint8_t digest[32], r[32], s[32], der[72];
  sha256(signedBytes.data(), signedBytes.size(), digest);
  hw.sign(priv.data(), digest, r, s);
  return Bytes(der, der + derSignature(r, s, der));
}

int main() {
  // ---- SHA-256 and HMAC, against the published answers
  CHECK(shaHex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(shaHex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(shaHex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  CHECK(shaHex(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  for (int n = 0; n < 200; n++) {                             // fed in odd pieces, it gives the same
    Bytes d = fill(n + rnd() % 300);
    uint8_t whole[32], pieces[32];
    sha256(d.data(), d.size(), whole);
    Sha256 s;
    s.init();
    for (size_t at = 0; at < d.size();) { size_t take = 1 + rnd() % 70; if (take > d.size() - at) take = d.size() - at; s.update(d.data() + at, take); at += take; }
    s.finish(pieces);
    CHECK(memcmp(whole, pieces, 32) == 0);
  }
  CHECK(hmacHex(Bytes(20, 0x0b), "Hi There") == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
  CHECK(hmacHex(Bytes{'J', 'e', 'f', 'e'}, "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
  CHECK(hmacHex(Bytes(131, 0xaa), "Test Using Larger Than Block-Size Key - Hash Key First") == "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
  {
    uint8_t a[8] = {1, 2, 3, 4, 5, 6, 7, 8}, b[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(sameBytes(a, b, 8));
    b[7] ^= 1; CHECK(!sameBytes(a, b, 8));
    b[7] ^= 1; b[0] ^= 0x80; CHECK(!sameBytes(a, b, 8));
    scrub(a, 8);
    CHECK(a[0] == 0 && a[7] == 0);
  }

  // ---- which numbers may be a private key
  {
    uint8_t v[32] = {0};
    CHECK(!validScalar(v));
    v[31] = 1; CHECK(validScalar(v));
    const uint8_t order[32] = {0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xBC, 0xE6, 0xFA, 0xAD, 0xA7, 0x17, 0x9E, 0x84, 0xF3, 0xB9, 0xCA, 0xC2, 0xFC, 0x63, 0x25, 0x51};
    memcpy(v, order, 32); CHECK(!validScalar(v));
    v[31] = 0x50; CHECK(validScalar(v));
    v[31] = 0x52; CHECK(!validScalar(v));
    memset(v, 0xFF, 32); CHECK(!validScalar(v));
    memset(v, 0x7F, 32); CHECK(validScalar(v));
    memcpy(v, order, 32); v[4] = 1; CHECK(!validScalar(v));
    CHECK(validScalar(known::PRIVATE));
  }

  // ---- a signature packed for a website
  {
    uint8_t r[32], s[32], out[80];
    memset(r, 0x11, 32); memset(s, 0x22, 32);
    CHECK(derSignature(r, s, out) == 70 && out[0] == 0x30 && out[1] == 68 && out[2] == 2 && out[3] == 32 && out[4] == 0x11 && out[36] == 2 && out[37] == 32 && out[38] == 0x22);
    r[0] = 0x80; s[0] = 0xFF;                                 // a first bit that is set gets a zero in front
    CHECK(derSignature(r, s, out) == 72 && out[1] == 70 && out[3] == 33 && out[4] == 0 && out[5] == 0x80 && out[38] == 33 && out[39] == 0 && out[40] == 0xFF);
    memset(r, 0, 32); r[2] = 0x7F; r[31] = 9; memset(s, 0, 32); s[1] = 0x80;   // zeros in front are dropped
    CHECK(derSignature(r, s, out) == 2 + 2 + 30 + 2 + 32 && out[3] == 30 && out[4] == 0x7F && out[34] == 2 && out[35] == 32 && out[36] == 0 && out[37] == 0x80);
    memset(r, 0, 32); memset(s, 0, 32); s[31] = 5;
    CHECK(derSignature(r, s, out) == 8 && out[1] == 6 && out[3] == 1 && out[4] == 0 && out[6] == 1 && out[7] == 5);
    for (int i = 0; i < 300; i++) {
      for (int k = 0; k < 32; k++) { r[k] = (uint8_t)rnd(); s[k] = (uint8_t)rnd(); }
      if (i % 3 == 0) r[0] = 0;
      if (i % 5 == 0) { s[0] = 0; s[1] = 0; }
      size_t n = derSignature(r, s, out);
      CHECK(n <= 72 && derFine(out, n));
    }
  }

  // ---- the certificate
  {
    uint8_t pub[65], tbs[TBS_LENGTH], sig[72], cert[MAX_CERTIFICATE + 8];
    for (auto& b : pub) b = (uint8_t)rnd();
    certificateBody(pub, tbs);
    CHECK(derFine(tbs, TBS_LENGTH) && tbs[0] == 0x30 && tbs[1] == 0x81 && tbs[2] == TBS_LENGTH - 3);
    CHECK(memcmp(tbs + 120, pub, 65) == 0);
    CHECK(memcmp(tbs + 31, "Login Key", 9) == 0 && memcmp(tbs + 85, "Login Key", 9) == 0);
    for (size_t n : {8u, 54u, 55u, 56u, 70u, 71u, 72u}) {     // every length a signature can have, and the two forms of the outer length
      memset(sig, 0, sizeof sig);
      sig[0] = 0x30; sig[1] = (uint8_t)(n - 2); sig[2] = 2; sig[3] = (uint8_t)(n - 7); sig[4 + n - 7] = 2; sig[5 + n - 7] = 1;
      memset(cert, 0xEE, sizeof cert);
      size_t total = certificateWrap(tbs, sig, n, cert);
      CHECK(derFine(sig, n) && derFine(cert, total) && total <= MAX_CERTIFICATE && cert[total] == 0xEE);
      CHECK(total == (TBS_LENGTH + 15 + n < 256 ? 3 : 4) + TBS_LENGTH + 15 + n);
    }
    CHECK(MAX_CERTIFICATE == 276);
  }

  // ---- what is kept in flash
  {
    Fake hw;
    Vault<Fake> v(hw);
    uint8_t a[32], b[32];
    CHECK(!v.loadSecret(a));
    CHECK(v.makeSecret(a) && v.loadSecret(b) && memcmp(a, b, 32) == 0);
    Vault<Fake> again(hw);
    CHECK(again.loadSecret(b) && memcmp(a, b, 32) == 0);
    hw.flash[20] ^= 0x10;                                     // one bit of the secret gone wrong: it is not trusted
    CHECK(!again.loadSecret(b));
    hw.flash[20] ^= 0x10;
    CHECK(again.loadSecret(b));

    // the count of logins, across restarts and across both blocks, more than twice round
    v.scan();
    CHECK(v.counter() == 0);
    uint32_t value = 0, last = 0;
    bool steady = true;
    for (uint32_t i = 1; i <= 70000; i++) {
      if (!v.bump(&value) || value != last + 1) steady = false;
      last = value;
      if (i % 9973 == 0) { Vault<Fake> fresh(hw); fresh.scan(); if (fresh.counter() != last) steady = false; }
    }
    CHECK(steady && last == 70000 && v.counter() == 70000);
    CHECK(hw.erases[1] == 2 && hw.erases[2] == 1 && hw.erases[0] == 1);   // 70,000 logins cost three erases
    CHECK(hw.raised == 0 && hw.unaligned == 0);
    v.wipe();
    CHECK(v.counter() == 0 && !v.loadSecret(a));
  }
  {
    // flash that was never erased, full of anything
    for (int kind = 0; kind < 3; kind++) {
      Fake hw;
      for (auto& b : hw.flash) b = kind == 0 ? 0x00 : kind == 1 ? (uint8_t)rnd() : 0xA5;
      Vault<Fake> v(hw);
      uint8_t a[32];
      uint32_t value = 0;
      v.scan();
      CHECK(!v.loadSecret(a) && v.counter() == 0);
      CHECK(v.makeSecret(a) && v.bump(&value) && value == 1 && v.bump(&value) && value == 2);
    }
  }
  {
    // The power goes during a write or an erase. The count may stand still or go one on. It never goes back.
    int back = 0, jumped = 0, stuck = 0, runs = 0;
    for (uint32_t start : {0u, 1u, 5u, 2047u, TICKS - 3, TICKS + 2, 2 * TICKS - 2, 2 * TICKS + 1}) {
      Fake base;
      Vault<Fake> v0(base);
      uint32_t value = 0;
      v0.scan();
      for (uint32_t i = 0; i < start; i++) v0.bump(&value);
      for (long cut = 1; cut <= 9; cut++) {
        for (int again = 0; again < 12; again++) {
          Fake hw = base;
          hw.ops = 0;
          hw.cutAt = cut;
          Vault<Fake> v(hw);
          v.scan();
          uint32_t handed = start;                            // the last number anybody saw
          for (int i = 0; i < 8; i++) if (v.bump(&value) && !hw.off) handed = value;
          hw.off = false;                                     // the power is back
          hw.cutAt = -1;
          Vault<Fake> after(hw);
          after.scan();
          runs++;
          if (after.counter() < handed) back++;
          if (after.counter() > handed + 1) jumped++;
          uint32_t before = after.counter();
          for (int i = 1; i <= 5; i++) if (!after.bump(&value) || value != before + i) stuck++;
        }
      }
    }
    CHECK(runs == 8 * 9 * 12 && back == 0);
    CHECK(jumped == 0);
    CHECK(stuck == 0);
    // and during the very first start, while the secret is written
    int odd = 0;
    for (long cut = 1; cut <= 2; cut++) {
      for (int again = 0; again < 40; again++) {
        Fake hw;
        hw.cutAt = cut;
        Key<Fake>* k = new Key<Fake>(hw);
        k->begin();
        delete k;
        hw.off = false;
        hw.cutAt = -1;
        k = new Key<Fake>(hw);
        if (!k->begin() || k->broken) odd++;
        delete k;
      }
    }
    CHECK(odd == 0);
  }

  // ---- the framing of messages over USB
  {
    Bench b;
    CHECK(b.key->fresh && !b.key->broken);
    Bytes nonce = fill(8);
    Answer a = b.ask(BROADCAST, CMD_INIT, nonce);
    CHECK(a.wellFormed && a.channel == BROADCAST && a.cmd == CMD_INIT && a.data.size() == 17 && a.packets == 1);
    CHECK(memcmp(a.data.data(), nonce.data(), 8) == 0 && a.data[11] == 1 && a.data[8] == 0 && a.data[12] == 2 && a.data[16] == CAP_WINK);
    uint32_t one = 1, two = b.open();
    CHECK(two == 2);
    a = b.ask(one, CMD_INIT, nonce);                          // on its own channel it keeps that channel
    CHECK(a.channel == one && a.data.size() == 17 && a.data[11] == 1);
    CHECK(b.ask(BROADCAST, CMD_INIT, fill(7)).data == Bytes{ERR_INVALID_LEN});
    a = b.ask(0, CMD_PING, fill(3));
    CHECK(a.cmd == CMD_ERROR && a.channel == 0 && a.data == Bytes{ERR_INVALID_CHANNEL});
    CHECK(b.ask(77, CMD_PING, fill(3)).data == Bytes{ERR_INVALID_CHANNEL});       // a channel nobody was given
    CHECK(b.ask(BROADCAST, CMD_PING, fill(3)).data == Bytes{ERR_INVALID_CHANNEL});

    for (size_t n : {0u, 1u, 56u, 57u, 58u, 115u, 116u, 117u, 1000u, 7608u, 7609u}) {
      Bytes d = fill(n);
      a = b.ask(two, CMD_PING, d);
      CHECK(a.wellFormed && a.cmd == CMD_PING && a.channel == two && a.data == d);
      CHECK(a.packets == 1 + (n > 57 ? (int)((n - 57 + 58) / 59) : 0));
    }
    b.hw.sent.clear();
    b.raw(Bench::first(two, CMD_PING, Bytes(), 7610));        // longer than the protocol allows
    a = b.take();
    CHECK(a.cmd == CMD_ERROR && a.data == Bytes{ERR_INVALID_LEN});
    b.raw(Bench::next(two, 0, fill(59), 0));                  // and its second part is not taken for anything
    CHECK(b.hw.sent.empty());

    a = b.ask(two, CMD_WINK, Bytes());
    CHECK(a.cmd == CMD_WINK && a.data.empty() && b.key->winking(b.now));
    b.wait(WINK_MS + 1);
    CHECK(!b.key->winking(b.now));
    for (uint8_t cmd : {(uint8_t)CMD_LOCK, (uint8_t)CMD_CBOR, (uint8_t)CMD_CANCEL, (uint8_t)0x80, (uint8_t)0xBB, (uint8_t)0xFF})
      CHECK(b.ask(two, cmd, fill(1)).data == Bytes{ERR_INVALID_CMD});

    // two programs at once: the second one is told to wait, and the first one is not disturbed
    Bytes d = fill(150);
    b.hw.sent.clear();
    b.raw(Bench::first(one, CMD_PING, d, d.size()));
    CHECK(b.hw.sent.empty());
    b.raw(Bench::first(two, CMD_PING, fill(5), 5));
    a = b.take();
    CHECK(a.channel == two && a.cmd == CMD_ERROR && a.data == Bytes{ERR_CHANNEL_BUSY});
    b.raw(Bench::first(BROADCAST, CMD_INIT, nonce, 8));
    a = b.take();
    CHECK(a.channel == BROADCAST && a.data == Bytes{ERR_CHANNEL_BUSY});
    b.raw(Bench::next(two, 0, d, 57));                        // a middle part from the wrong program: ignored
    CHECK(b.hw.sent.empty());
    b.raw(Bench::next(one, 0, d, 57));
    b.raw(Bench::next(one, 1, d, 116));
    a = b.take();
    CHECK(a.wellFormed && a.channel == one && a.data == d);

    // parts out of order
    b.raw(Bench::first(one, CMD_PING, d, d.size()));
    b.raw(Bench::next(one, 1, d, 57));
    a = b.take();
    CHECK(a.cmd == CMD_ERROR && a.data == Bytes{ERR_INVALID_SEQ});
    b.raw(Bench::next(one, 0, d, 57));
    CHECK(b.hw.sent.empty());                                 // the message is forgotten
    CHECK(b.ask(two, CMD_PING, fill(4)).cmd == CMD_PING);     // and the key is free again

    // a new start in the middle of a message
    b.raw(Bench::first(one, CMD_PING, d, d.size()));
    b.raw(Bench::first(one, CMD_PING, d, d.size()));
    CHECK(b.take().data == Bytes{ERR_INVALID_SEQ});
    b.raw(Bench::first(one, CMD_PING, d, d.size()));
    b.raw(Bench::first(one, CMD_INIT, nonce, 8));             // "forget it, start again" is allowed
    a = b.take();
    CHECK(a.cmd == CMD_INIT && a.channel == one && a.data.size() == 17);
    b.raw(Bench::next(one, 0, d, 57));
    CHECK(b.hw.sent.empty());

    // a message that never ends
    b.raw(Bench::first(one, CMD_PING, d, d.size()));
    b.wait(MESSAGE_MS - 10);
    CHECK(b.hw.sent.empty());
    b.wait(20);
    a = b.take();
    CHECK(a.channel == one && a.cmd == CMD_ERROR && a.data == Bytes{ERR_MSG_TIMEOUT});
    b.wait(5000);
    CHECK(b.hw.sent.empty());
    CHECK(b.ask(two, CMD_PING, d).data == d);
  }

  // ---- the commands of a security key
  {
    Bench b;
    uint32_t ch = b.open();
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 0, 0, 0}) == Bytes({'U', '2', 'F', '_', 'V', '2'}) && b.sw == SW_OK);
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0}).size() == 6 && b.sw == SW_OK);                 // the short forms too
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 0}).size() == 6 && b.sw == SW_OK);
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 0, 0, 0, 0, 0}).size() == 6 && b.sw == SW_OK);
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 1, 9}).empty() && b.sw == SW_WRONG_LENGTH);     // data where none belongs
    CHECK(b.apdu(ch, {0, INS_VERSION, 0}).empty() && b.sw == SW_WRONG_LENGTH);
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 0, 0}).empty() && b.sw == SW_WRONG_LENGTH);
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 0, 0, 3, 1, 2}).empty() && b.sw == SW_WRONG_LENGTH);   // says 3 bytes, brings 2
    CHECK(b.apdu(ch, {0, INS_VERSION, 0, 0, 3, 1, 2}).empty() && b.sw == SW_WRONG_LENGTH);
    CHECK(b.apdu(ch, {0x80, INS_VERSION, 0, 0, 0, 0, 0}).empty() && b.sw == SW_CLA);
    CHECK(b.apdu(ch, {0, 0x55, 0, 0, 0, 0, 0}).empty() && b.sw == SW_INS);
    CHECK(b.apdu(ch, {}).empty() && b.sw == SW_WRONG_LENGTH);

    Bytes challenge = fill(32), app = fill(32), other = fill(32);
    CHECK(b.u2f(ch, INS_REGISTER, 0, fill(63)).empty() && b.sw == SW_WRONG_LENGTH);
    CHECK(b.u2f(ch, INS_REGISTER, 0, fill(65)).empty() && b.sw == SW_WRONG_LENGTH);

    // a press while nobody asks is worth nothing
    b.press();
    CHECK(!b.key->asking(b.now));
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_NEED_TOUCH);
    CHECK(b.key->asking(b.now));
    b.wait(300);
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_NEED_TOUCH);
    CHECK(b.key->registered == 0);

    // a press while a website asks: the key makes a pair of keys
    b.press();
    Bytes reg = b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    CHECK(b.sw == SW_OK && b.key->registered == 1 && !b.key->asking(b.now));
    CHECK(reg.size() > 131 + 200 && reg[0] == 0x05 && reg[1] == 0x04 && reg[66] == 64);
    Bytes pub(reg.begin() + 1, reg.begin() + 66), handle(reg.begin() + 67, reg.begin() + 131);
    const uint8_t* secret = b.hw.flash + 4;
    Bytes priv = mac(secret, 1, app, handle.data());
    uint8_t expectPub[65];
    b.hw.publicKey(priv.data(), expectPub);
    CHECK(memcmp(pub.data(), expectPub, 65) == 0);                                          // the private key comes from the secret, the website and the handle
    CHECK(mac(secret, 2, app, handle.data()) == Bytes(handle.begin() + 32, handle.end()));  // and the handle is sealed with the same secret
    size_t certLength = 4 + ((reg[133] << 8) | reg[134]);
    CHECK(reg[131] == 0x30 && reg[132] == 0x82 && derFine(reg.data() + 131, certLength));
    Bytes cert(reg.begin() + 131, reg.begin() + 131 + certLength), sig(reg.begin() + 131 + certLength, reg.end());
    CHECK(memcmp(cert.data() + 4 + 120, pub.data(), 65) == 0);                              // the certificate carries this very key
    Bytes tbs(cert.begin() + 4, cert.begin() + 4 + TBS_LENGTH);
    Bytes certSig(cert.begin() + 4 + TBS_LENGTH + 15, cert.end());
    CHECK(certSig == fakeSignature(b.hw, priv, tbs));                                       // and is signed with it
    CHECK(sig == fakeSignature(b.hw, priv, join({Bytes{0}, app, challenge, handle, pub})));
    CHECK(derFine(sig.data(), sig.size()));

    // one press, one answer
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_NEED_TOUCH);
    b.key->tick(b.now, true);                                 // a button held down for a long time is one press
    for (int i = 0; i < 20; i++) { b.now += 100; b.key->tick(b.now, true); }
    Bytes reg2 = b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    CHECK(b.sw == SW_OK);
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_NEED_TOUCH);
    for (int i = 0; i < 20; i++) { b.now += 100; b.key->tick(b.now, true); b.u2f(ch, INS_REGISTER, 0, join({challenge, app})); CHECK(b.sw == SW_NEED_TOUCH); }
    b.key->tick(b.now, false);
    CHECK(Bytes(reg2.begin() + 67, reg2.begin() + 131) != handle);                          // every registration is a new key

    // a press too late after the asking, and an answer fetched too late after the press
    b.wait(ASK_MS + 1);
    CHECK(!b.key->asking(b.now));
    b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    b.wait(ASK_MS + 1);
    b.press();
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_NEED_TOUCH);
    b.press();
    b.wait(TOUCH_MS + 1);
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_NEED_TOUCH);
    b.wait(ASK_MS + 1);

    // logging in
    Bytes login = join({challenge, app, Bytes{64}, handle});
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_CHECK_ONLY, login).empty() && b.sw == SW_NEED_TOUCH);          // "is this yours?" yes
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_CHECK_ONLY, join({challenge, other, Bytes{64}, handle})).empty() && b.sw == SW_WRONG_DATA);   // not for another website
    Bytes bent = handle;
    bent[40] ^= 1;
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_CHECK_ONLY, join({challenge, app, Bytes{64}, bent})).empty() && b.sw == SW_WRONG_DATA);
    bent = handle;
    bent[3] ^= 0x20;
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, join({challenge, app, Bytes{64}, bent})).empty() && b.sw == SW_WRONG_DATA);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, join({challenge, app, Bytes{63}, Bytes(handle.begin(), handle.end() - 1)})).empty() && b.sw == SW_WRONG_DATA);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, join({challenge, app, Bytes{0}})).empty() && b.sw == SW_WRONG_DATA);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, join({challenge, app, Bytes{64}, handle, Bytes{1}})).empty() && b.sw == SW_WRONG_LENGTH);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, join({challenge, app})).empty() && b.sw == SW_WRONG_LENGTH);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, 0x00, login).empty() && b.sw == SW_WRONG_P1);
    CHECK(b.key->counter() == 0 && b.key->logins == 0);
    b.wait(ASK_MS + 1);
    CHECK(!b.key->asking(b.now));                             // none of that made the light blink

    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login).empty() && b.sw == SW_NEED_TOUCH && b.key->asking(b.now));
    b.press();
    Bytes out = b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    CHECK(b.sw == SW_OK && out.size() > 5 && out[0] == 0x01 && out[1] == 0 && out[2] == 0 && out[3] == 0 && out[4] == 1);
    CHECK(Bytes(out.begin() + 5, out.end()) == fakeSignature(b.hw, priv, join({app, Bytes{1, 0, 0, 0, 1}, challenge})));
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login).empty() && b.sw == SW_NEED_TOUCH);
    Bytes challenge2 = fill(32);
    Bytes login2 = join({challenge2, app, Bytes{64}, handle});
    b.press();
    out = b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login2);
    CHECK(b.sw == SW_OK && out[4] == 2 && Bytes(out.begin() + 5, out.end()) == fakeSignature(b.hw, priv, join({app, Bytes{1, 0, 0, 0, 2}, challenge2})));
    // "sign without a press" is asked for: this key wants the press all the same, and says so honestly
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN_NO_TOUCH, login).empty() && b.sw == SW_NEED_TOUCH);
    b.press();
    out = b.u2f(ch, INS_AUTHENTICATE, P1_SIGN_NO_TOUCH, login);
    CHECK(b.sw == SW_OK && out[0] == 0x01 && out[4] == 3 && b.key->logins == 3);
    // the short form of the same command
    Bytes shortForm = {0, INS_AUTHENTICATE, P1_CHECK_ONLY, 0, (uint8_t)login.size()};
    shortForm.insert(shortForm.end(), login.begin(), login.end());
    CHECK(b.apdu(ch, shortForm).empty() && b.sw == SW_NEED_TOUCH);
    shortForm.push_back(0);
    CHECK(b.apdu(ch, shortForm).empty() && b.sw == SW_NEED_TOUCH);

    // unplugged and plugged in again: the same key, and the count goes on
    b.reboot();
    CHECK(!b.key->fresh && b.key->counter() == 3);
    ch = b.open();
    b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    b.press();
    out = b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    CHECK(b.sw == SW_OK && out[4] == 4 && Bytes(out.begin() + 5, out.end()) == fakeSignature(b.hw, priv, join({app, Bytes{1, 0, 0, 0, 4}, challenge})));

    // the curve arithmetic fails: the key says so and gives nothing away
    b.hw.failSign = true;
    b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    b.press();
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login).empty() && b.sw == SW_BROKEN);
    b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    b.press();
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_BROKEN);
    b.hw.failSign = false;
    b.hw.failKey = true;
    b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    b.press();
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).empty() && b.sw == SW_BROKEN);
    b.hw.failKey = false;

    // wipe: asked for, and not confirmed
    uint8_t before[32];
    memcpy(before, b.hw.flash + 4, 32);
    b.key->armWipe(b.now);
    CHECK(b.key->asking(b.now));
    b.wait(WIPE_MS + 1);
    b.press();
    CHECK(!b.key->wiped && memcmp(before, b.hw.flash + 4, 32) == 0);
    // wipe: asked for, and confirmed with the button
    b.key->armWipe(b.now);
    b.wait(500);
    b.press();
    CHECK(b.key->wiped && memcmp(before, b.hw.flash + 4, 32) != 0 && b.key->counter() == 0 && !b.key->broken);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_CHECK_ONLY, login).empty() && b.sw == SW_WRONG_DATA);   // the old registration is gone for good
    b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    b.press();
    CHECK(b.u2f(ch, INS_REGISTER, 0, join({challenge, app})).size() > 300 && b.sw == SW_OK);
  }
  {
    // flash that takes nothing: the key refuses to work
    Fake hw;
    hw.off = true;
    Key<Fake>* k = new Key<Fake>(hw);
    CHECK(!k->begin() && k->broken);
    delete k;
    Bench b;
    uint32_t ch = b.open();
    b.key->broken = true;
    CHECK(b.u2f(ch, INS_REGISTER, 0, fill(64)).empty() && b.sw == SW_BROKEN);
    CHECK(b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, join({fill(64), Bytes{64}, fill(64)})).empty() && b.sw == SW_BROKEN);
    // the count cannot be written: no signature leaves the key
    Bench c;
    ch = c.open();
    Bytes challenge = fill(32), app = fill(32);
    c.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    c.press();
    Bytes reg = c.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    Bytes login = join({challenge, app, Bytes{64}, Bytes(reg.begin() + 67, reg.begin() + 131)});
    c.hw.off = true;
    c.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    c.press();
    CHECK(c.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login).empty() && c.sw == SW_BROKEN);
    c.hw.off = false;
    c.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    c.press();
    Bytes out = c.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    CHECK(c.sw == SW_OK && out[4] == 1);
  }

  // ---- anything at all can arrive over USB
  {
    Bench b;
    uint32_t ch = b.open();
    Bytes challenge = fill(32), app = fill(32);
    b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    b.press();
    Bytes reg = b.u2f(ch, INS_REGISTER, 0, join({challenge, app}));
    Bytes login = join({challenge, app, Bytes{64}, Bytes(reg.begin() + 67, reg.begin() + 131)});
    uint32_t loginsBefore = b.key->logins, registeredBefore = b.key->registered;
    bool shapes = true;
    for (int round = 0; round < 40000; round++) {
      Bytes p = fill(REPORT);
      if (round % 2) { p[0] = p[1] = p[2] = 0; p[3] = (uint8_t)(rnd() % 4); }             // mostly channels that exist
      if (round % 3 == 0) { static const uint8_t cmds[] = {CMD_MSG, CMD_PING, CMD_INIT, CMD_WINK, CMD_LOCK}; p[4] = cmds[rnd() % 5]; p[5] = 0; p[6] = (uint8_t)(rnd() % 90); }
      if (round % 5 == 0) { p[7] = 0; p[8] = (uint8_t)(1 + rnd() % 3); }                   // real commands, odd contents
      b.raw(p);
      for (auto& s : b.hw.sent) if (s.size() != REPORT) shapes = false;
      b.hw.sent.clear();
      if (round % 11 == 0) b.wait(rnd() % 400);
    }
    CHECK(shapes);
    // the button was never pressed in all of that: nothing was signed and nothing was registered
    CHECK(b.key->logins == loginsBefore && b.key->registered == registeredBefore && b.key->counter() == 0);
    b.wait(MESSAGE_MS + 1);
    b.hw.sent.clear();
    ch = b.open();
    b.wait(ASK_MS + TOUCH_MS);
    b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    b.press();
    Bytes out = b.u2f(ch, INS_AUTHENTICATE, P1_SIGN, login);
    CHECK(b.sw == SW_OK && out[4] == 1);                      // and the key still works
  }

  if (failed) { printf("key: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("key: all %d checks passed\n", checks);
  return 0;
}
