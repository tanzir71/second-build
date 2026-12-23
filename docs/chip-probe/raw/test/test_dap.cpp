// Checks of the rules of Chip Probe on a computer:  g++ -std=c++17 test_dap.cpp -o t && ./t
// The chip at the other end of the two wires is pretended here, bit by bit, the way the Arm Debug Interface describes it.
#include <initializer_list>
#include <map>
#include <stdio.h>
#include <utility>
#include <vector>
#include "../firmware/chip_probe/dap_logic.h"

static int checks = 0, failed = 0;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t seed = 7;
static uint32_t rnd() { seed = seed * 1664525u + 1013904223u; return seed >> 8; }
using namespace dap;

// ---------------------------------------------------------------- a pretend chip
struct Chip {
  // what kind of chip it is
  bool present = true;
  uint32_t idcode = 0x0BC12477;
  bool sleeps = false;              // it needs its wake-up call and its core number first, like the Pico
  uint32_t coreId = 0x01002927;
  // things a test can ask of it
  int waits = 0;                    // say "wait" this many times
  bool faultNext = false;           // say "fault" to the next transfer through the access port
  bool badParity = false;           // send the next read with a wrong parity bit
  bool alwaysData = false;          // it expects the data part even after "wait" and "fault"
  int ctrlLag = 0;                  // the power answer shows only after this many reads
  // its state
  bool swd = false, awake = true, locked = true, fresh = false, selected = true;
  int trn = 1;
  uint32_t select = 0, ctrl = 0, rdbuff = 0, csw = 0, tar = 0, lastAbort = 0;
  bool stickyErr = false, wdataErr = false, resetLow = false;
  std::map<uint32_t, uint32_t> mem;
  // the line, seen from the chip
  bool driving = false, out = true;
  int conflicts = 0, lineResets = 0, idleZeros = 0, floatingWrites = 0;
  std::vector<uint8_t> log;         // every request the chip took
  // reading the line
  enum State { RESET_HIGH, SEARCH, REQUEST, TURN_TO_CHIP, ACK, DATA_OUT, TURN_BEFORE_WRITE, DATA_IN, SKIP } state = SEARCH;
  int n = 0, ones = 0, sinceAlert = 1000;
  uint8_t req = 0, ack = 0;
  uint32_t value = 0, sr16 = 0, sr12 = 0;
  uint64_t alertLo = 0, alertHi = 0;
  bool parity = false, tsel = false, alertSeen = false;

  explicit Chip(bool sleeper = false) : sleeps(sleeper) { if (sleeps) { awake = false; selected = false; } }

  static bool parity32(uint32_t v) { bool p = false; for (int i = 0; i < 32; i++) p ^= ((v >> i) & 1) != 0; return p; }

  void lineReset() {
    lineResets++;
    locked = false;
    fresh = true;
    trn = 1;
    selected = !sleeps;
    state = RESET_HIGH;
  }

  uint32_t ctrlRead() {
    if (ctrlLag > 0) { ctrlLag--; return ctrl; }
    return ctrl | ((ctrl & 0x50000000) << 1);
  }

  uint32_t readReg(bool ap, int addr) {
    if (!ap) {
      if (addr == 0x0) return idcode;
      if (addr == 0x4) return (select & 1) ? (uint32_t)((trn - 1) << 8) : ctrlRead();
      if (addr == 0x8) return 0;
      return rdbuff;
    }
    uint32_t was = rdbuff, reg = (select & 0xF0) | (uint32_t)addr;
    if (reg == 0x00) rdbuff = csw;
    else if (reg == 0x04) rdbuff = tar;
    else if (reg == 0x0C) { rdbuff = mem.count(tar) ? mem[tar] : 0; if ((csw & 0x30) == 0x10) tar += 4; }
    else if (reg == 0xFC) rdbuff = 0x04770031;
    else rdbuff = 0;
    return was;
  }

  void writeReg(bool ap, int addr, uint32_t v) {
    if (!ap) {
      if (addr == 0x0) { lastAbort = v; if (v & 4) stickyErr = false; if (v & 8) wdataErr = false; }
      else if (addr == 0x4) { if (select & 1) trn = (int)((v >> 8) & 3) + 1; else ctrl = v & 0x5FFFFFF0; }
      else if (addr == 0x8) select = v;
      return;
    }
    uint32_t reg = (select & 0xF0) | (uint32_t)addr;
    if (reg == 0x00) csw = v;
    else if (reg == 0x04) tar = v;
    else if (reg == 0x0C) { mem[tar] = v; if ((csw & 0x30) == 0x10) tar += 4; }
  }

  // One rising clock edge. `hostDrives` and `bit` say what the probe has on the data line.
  void rise(bool hostDrives, bool bit) {
    if (!present) return;
    if (hostDrives && driving) conflicts++;
    bool in = hostDrives ? bit : true;                     // a line nobody drives is pulled high

    if (!driving) {                                        // the chip always listens for these, whatever else goes on
      sr16 = (sr16 >> 1) | (in ? 0x8000u : 0);
      if (sr16 == 0xE79E && !sleeps) swd = true;
      alertLo = (alertLo >> 1) | (alertHi << 63);
      alertHi = (alertHi >> 1) | ((uint64_t)in << 63);
      sinceAlert++;
      if (alertLo == 0x86852D956209F392ull && alertHi == 0x19BC0EA2E3DDAFE9ull) { alertSeen = true; sinceAlert = 0; }
      sr12 = (sr12 >> 1) | (in ? 0x800u : 0);
      if (alertSeen && sinceAlert == 12) { alertSeen = false; if (sr12 == 0x1A0) { awake = true; swd = true; } }
      ones = in ? ones + 1 : 0;
      if (ones == 50 && swd && awake) { lineReset(); return; }
    } else {
      ones = 0;
    }

    switch (state) {
      case RESET_HIGH:
        if (!in) state = SEARCH;
        return;
      case SEARCH:
        if (locked || !swd || !awake) return;
        if (in) { state = REQUEST; req = 1; n = 1; } else idleZeros++;
        return;
      case REQUEST: {
        if (in) req |= (uint8_t)(1 << n);
        if (++n < 8) return;
        bool ap = req & 2, rnw = req & 4, a2 = req & 8, a3 = req & 16, par = req & 32, stop = req & 64, park = req & 128;
        int addr = (a2 ? 4 : 0) | (a3 ? 8 : 0);
        if (par != (ap ^ rnw ^ a2 ^ a3) || stop || !park) { locked = true; state = SEARCH; return; }
        bool isId = !ap && rnw && addr == 0, isTsel = !ap && !rnw && addr == 0xC;
        if (!selected) {
          if (!isTsel) { locked = true; state = SEARCH; return; }
          tsel = true; state = TURN_BEFORE_WRITE; n = 5;   // no answer to this one: five clocks, then the number
          return;
        }
        if (fresh && !isId) { locked = true; state = SEARCH; return; }
        fresh = false;
        log.push_back(req);
        if (waits > 0) { waits--; ack = T_WAIT; }
        else if (faultNext && ap) { faultNext = false; stickyErr = true; ack = T_FAULT; }
        else if (stickyErr && !(!ap && ((rnw && addr <= 4) || (!rnw && addr == 0)))) ack = T_FAULT;
        else { ack = T_OK; if (rnw) value = readReg(ap, addr); }
        state = TURN_TO_CHIP; n = trn;
        return;
      }
      case TURN_TO_CHIP:
        if (--n == 0) { driving = true; out = ack & 1; state = ACK; n = 0; }
        return;
      case ACK: {
        n++;
        if (n == 1) { out = (ack >> 1) & 1; return; }
        if (n == 2) { out = (ack >> 2) & 1; return; }
        bool rnw = req & 4;
        if (ack == T_OK && rnw) { state = DATA_OUT; n = 0; out = value & 1; parity = parity32(value) ^ badParity; badParity = false; return; }
        driving = false;
        if (ack == T_OK) { tsel = false; state = TURN_BEFORE_WRITE; n = trn; return; }
        state = SKIP; n = trn + (alwaysData ? 33 : 0);
        return;
      }
      case DATA_OUT:
        n++;
        if (n < 32) out = (value >> n) & 1;
        else if (n == 32) out = parity;
        else { driving = false; state = SKIP; n = trn; }
        return;
      case TURN_BEFORE_WRITE:
        if (--n == 0) { state = DATA_IN; n = 0; value = 0; parity = false; }
        return;
      case DATA_IN:
        if (!hostDrives) floatingWrites++;
        if (n < 32) { if (in) value |= (uint32_t)1 << n; parity ^= in; n++; return; }
        if (tsel) { if (parity == in && value == coreId) selected = true; else locked = true; }
        else if (parity == in) writeReg(req & 2, ((req & 8) ? 4 : 0) | ((req & 16) ? 8 : 0), value);
        else wdataErr = true;
        state = SEARCH;
        return;
      case SKIP:
        if (--n == 0) state = SEARCH;
        return;
    }
  }
};

// ---------------------------------------------------------------- the pins of the probe, joined to that chip
struct SimPins {
  Chip& chip;
  bool clk = true, dout = true, drive = false, on = false, rst = true;
  long halves = 0, clocks = 0;
  uint32_t hz = 0;
  uint64_t waited = 0;
  long abortAfter = -1;
  volatile bool* abortFlag = nullptr;
  explicit SimPins(Chip& c) : chip(c) {}
  void clock(bool high) {
    if (high && !clk) {
      clocks++;
      chip.rise(on && drive, dout);
      if (abortAfter > 0 && --abortAfter == 0 && abortFlag) *abortFlag = true;
    }
    clk = high;
  }
  void data(bool high) { dout = high; }
  void dataOut(bool o) { drive = o; }
  bool dataIn() { if (on && drive) return dout; if (chip.present && chip.driving) return chip.out; return true; }
  void reset(bool high) { rst = high; chip.resetLow = !high; }
  bool resetIn() { return rst; }
  void half() { halves++; }
  void setClock(uint32_t h) { hz = h; }
  void waitUs(uint32_t us) { waited += us; }
  void power(bool o) { on = o; }
};

static const Names NAMES = {"Second Build", "Chip Probe CMSIS-DAP", "A1B2C3", "0.1"};

struct Bench {
  Chip chip;
  SimPins pins;
  Probe<SimPins> probe;
  uint8_t in[PACKET + 32], out[PACKET + 32];
  int len = 0;
  explicit Bench(bool sleeper = false) : chip(sleeper), pins(chip), probe(pins, NAMES) { pins.abortFlag = &probe.abortNow; }

  // one command. The buffers have a fence of known bytes around them, and the fence must stay whole.
  int raw(const std::vector<uint8_t>& bytes) {
    memset(in, 0xA5, sizeof in);
    memset(out, 0x5A, sizeof out);
    memset(in + 16, 0, PACKET);
    for (size_t i = 0; i < bytes.size() && i < (size_t)PACKET; i++) in[16 + i] = bytes[i];
    len = probe.process(in + 16, out + 16);
    for (int i = 0; i < 16; i++) if (in[i] != 0xA5 || in[16 + PACKET + i] != 0xA5 || out[i] != 0x5A || out[16 + PACKET + i] != 0x5A) return -1;
    return len;
  }
  uint8_t r(int i) { return out[16 + i]; }
  uint32_t r32(int i) { return get32(out + 16 + i); }

  // a list of transfers: {request, data}. Data is used for writes and for "match" reads.
  int transfer(std::initializer_list<std::pair<int, uint32_t>> list) {
    std::vector<uint8_t> b = {ID_TRANSFER, 0, (uint8_t)list.size()};
    for (auto& t : list) {
      b.push_back((uint8_t)t.first);
      if (!(t.first & R_READ) || (t.first & R_MATCH_VALUE)) for (int i = 0; i < 4; i++) b.push_back((uint8_t)(t.second >> (8 * i)));
    }
    return raw(b);
  }
  void ones(int bits) { std::vector<uint8_t> b = {ID_SWJ_SEQUENCE, (uint8_t)bits}; for (int i = 0; i < (bits + 7) / 8; i++) b.push_back(0xFF); raw(b); }

  // what every debug program does first: ask for the wires, switch the chip to SWD, read its number
  uint32_t wake() {
    raw({ID_CONNECT, 1});
    ones(56);
    raw({ID_SWJ_SEQUENCE, 16, 0x9E, 0xE7});
    ones(56);
    raw({ID_SWJ_SEQUENCE, 8, 0});
    transfer({{DP_IDCODE | R_READ, 0}});
    return r32(3);
  }
};

int main() {
  // ---- the byte that starts a transfer
  CHECK(requestByte(DP_IDCODE | R_READ) == 0xA5);
  CHECK(requestByte(DP_ABORT) == 0x81);
  CHECK(requestByte(DP_CTRL) == 0xA9 && requestByte(DP_CTRL | R_READ) == 0x8D);
  CHECK(requestByte(DP_SELECT) == 0xB1 && requestByte(DP_RDBUFF | R_READ) == 0xBD && requestByte(DP_TARGETSEL) == 0x99);
  CHECK(requestByte(R_AP | R_READ | R_A2 | R_A3) == 0x9F && requestByte(R_AP) == 0xA3 && requestByte(R_AP | R_A2) == 0x8B);
  for (int four = 0; four < 16; four++) {
    uint8_t b = requestByte((uint8_t)four);
    int set = 0;
    for (int i = 1; i <= 5; i++) set += (b >> i) & 1;
    CHECK((b & 1) && !(b & 0x40) && (b & 0x80) && set % 2 == 0 && ((b >> 1) & 0x0F) == four);
  }

  // ---- what the probe says about itself
  {
    Bench b;
    CHECK(b.raw({ID_INFO, 0x01}) == 15 && b.r(0) == 0 && b.r(1) == 13 && !strcmp((char*)b.out + 18, "Second Build"));
    CHECK(b.raw({ID_INFO, 0x02}) == 23 && b.r(1) == 21 && !strcmp((char*)b.out + 18, "Chip Probe CMSIS-DAP"));
    CHECK(b.raw({ID_INFO, 0x03}) == 9 && !strcmp((char*)b.out + 18, "A1B2C3"));
    CHECK(b.raw({ID_INFO, 0x04}) == 8 && !strcmp((char*)b.out + 18, "1.2.0"));
    CHECK(b.raw({ID_INFO, 0x09}) == 6 && !strcmp((char*)b.out + 18, "0.1"));
    for (int id : {0x05, 0x06, 0x07, 0x08, 0xF1, 0xFB, 0xFC, 0x55}) CHECK(b.raw({ID_INFO, (uint8_t)id}) == 2 && b.r(1) == 0);
    CHECK(b.raw({ID_INFO, 0xF0}) == 3 && b.r(1) == 1 && b.r(2) == 0x01);            // SWD only
    CHECK(b.raw({ID_INFO, 0xFE}) == 3 && b.r(1) == 1 && b.r(2) == 1);
    CHECK(b.raw({ID_INFO, 0xFF}) == 4 && b.r(1) == 2 && b.r(2) == 64 && b.r(3) == 0);
    CHECK(b.raw({ID_INFO, 0xFD}) == 6 && b.r(1) == 4 && b.r32(2) == 0);
    for (int id : {0x0B, 0x14, 0x15, 0x16, 0x17, 0x1E, 0x7E, 0x7F, 0x80, 0x9F, 0xAB, 0xFF}) CHECK(b.raw({(uint8_t)id, 1, 2, 3}) == 1 && b.r(0) == 0xFF);
    CHECK(b.raw({ID_HOST_STATUS, 0, 1}) == 2 && b.r(1) == DAP_OK && b.probe.hostConnected && !b.probe.hostRunning);
    CHECK(b.raw({ID_HOST_STATUS, 1, 1}) == 2 && b.probe.hostRunning);
    CHECK(b.raw({ID_HOST_STATUS, 0, 0}) == 2 && !b.probe.hostConnected && b.probe.hostRunning);
    CHECK(b.raw({ID_RESET_TARGET}) == 3 && b.r(1) == DAP_OK && b.r(2) == 0);
    CHECK(b.raw({ID_DELAY, 0x10, 0x27}) == 2 && b.r(1) == DAP_OK && b.pins.waited == 10000);
    CHECK(b.raw({ID_SWJ_CLOCK, 0, 0, 0, 0}) == 2 && b.r(1) == DAP_ERROR && b.pins.hz == 0);
    CHECK(b.raw({ID_SWJ_CLOCK, 0x40, 0x42, 0x0F, 0}) == 2 && b.r(1) == DAP_OK && b.pins.hz == 1000000 && b.probe.clockHz == 1000000);
    CHECK(b.raw({ID_TRANSFER_ABORT}) == 0);
  }

  // ---- before a program asks for the wires, nothing goes out
  {
    Bench b;
    CHECK(!b.pins.on && !b.pins.drive);
    CHECK(b.transfer({{DP_IDCODE | R_READ, 0}}) == 3 && b.r(1) == 0 && b.r(2) == 0 && b.pins.clocks == 0);
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 2, 0, DP_IDCODE | R_READ}) == 4 && b.r(1) == 0 && b.r(3) == 0 && b.pins.clocks == 0);
    CHECK(b.raw({ID_SWJ_SEQUENCE, 8, 0xFF}) == 2 && b.r(1) == DAP_ERROR && b.pins.clocks == 0);
    CHECK(b.raw({ID_WRITE_ABORT, 0, 0x1E, 0, 0, 0}) == 2 && b.r(1) == DAP_ERROR && b.pins.clocks == 0);
    CHECK(b.raw({ID_SWD_SEQUENCE, 1, 8, 0xFF}) == 2 && b.r(1) == DAP_ERROR && b.pins.clocks == 0);
    CHECK(b.raw({ID_CONNECT, 2}) == 2 && b.r(1) == 0 && !b.pins.on);                 // JTAG: not here
    CHECK(b.raw({ID_CONNECT, 0}) == 2 && b.r(1) == 1 && b.pins.on && b.pins.drive && b.pins.clk && b.pins.dout && b.pins.rst);
    CHECK(b.raw({ID_DISCONNECT}) == 2 && b.r(1) == DAP_OK && !b.pins.on && !b.pins.drive && !b.probe.connected);
    CHECK(b.raw({ID_CONNECT, 1}) == 2 && b.r(1) == 1 && b.probe.connected);
  }

  // ---- waking a chip and reading its number
  {
    Bench b;
    CHECK(b.chip.locked && !b.chip.swd);
    CHECK(b.wake() == 0x0BC12477);
    CHECK(b.len == 7 && b.r(1) == 1 && b.r(2) == T_OK);
    CHECK(b.chip.swd && b.chip.lineResets == 1 && !b.chip.locked && b.chip.conflicts == 0);   // the ones before the switch do not count yet
    CHECK(b.chip.log.size() == 1 && b.chip.log[0] == 0xA5);
    CHECK(b.pins.halves == 2 * b.pins.clocks);                                       // two half clocks for every bit
    long before = b.pins.clocks;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.pins.clocks - before == 46 && b.r32(3) == 0x0BC12477);                   // 8 + 1 + 3 + 33 + 1
    before = b.pins.clocks;
    b.transfer({{DP_ABORT, 0x1E}});
    CHECK(b.pins.clocks - before == 92 && b.r(1) == 1 && b.r(2) == T_OK && b.chip.lastAbort == 0x1E);   // the write, and a read to check it
    CHECK(b.chip.log.size() == 4 && b.chip.log[2] == 0x81 && b.chip.log[3] == 0xBD);

    // power up, the way debug programs do, in one message
    CHECK(b.transfer({{DP_SELECT, 0}, {DP_CTRL, 0x50000000}, {DP_CTRL | R_READ, 0}}) == 7);
    CHECK(b.r(1) == 3 && b.r(2) == T_OK && b.r32(3) == 0xF0000000);

    // one read through the access port: the value comes one transfer late, and the probe fetches it
    size_t n0 = b.chip.log.size();
    CHECK(b.transfer({{DP_SELECT, 0xF0}, {R_AP | R_READ | R_A2 | R_A3, 0}}) == 7);
    CHECK(b.r(1) == 2 && b.r(2) == T_OK && b.r32(3) == 0x04770031);
    CHECK(b.chip.log.size() == n0 + 3 && b.chip.log[n0] == 0xB1 && b.chip.log[n0 + 1] == 0x9F && b.chip.log[n0 + 2] == 0xBD);

    // memory: set up, write three words one by one, read them back in one message
    b.transfer({{DP_SELECT, 0}, {R_AP, 0x23000012}, {R_AP | R_A2, 0x20000000}, {R_AP | R_A2 | R_A3, 11}, {R_AP | R_A2 | R_A3, 22}, {R_AP | R_A2 | R_A3, 33}});
    CHECK(b.r(1) == 6 && b.r(2) == T_OK && b.chip.mem[0x20000000] == 11 && b.chip.mem[0x20000004] == 22 && b.chip.mem[0x20000008] == 33);
    CHECK(b.chip.tar == 0x2000000C && b.chip.csw == 0x23000012);
    n0 = b.chip.log.size();
    CHECK(b.transfer({{R_AP | R_A2, 0x20000000}, {R_AP | R_READ | R_A2 | R_A3, 0}, {R_AP | R_READ | R_A2 | R_A3, 0}, {R_AP | R_READ | R_A2 | R_A3, 0}}) == 15);
    CHECK(b.r(1) == 4 && b.r(2) == T_OK && b.r32(3) == 11 && b.r32(7) == 22 && b.r32(11) == 33);
    CHECK(b.chip.log.size() == n0 + 5 && b.chip.log.back() == 0xBD);                 // three reads cost four transfers, not six

    // reads and writes mixed: every value lands in its own place
    b.chip.mem[0x20000100] = 0xCAFE0001; b.chip.mem[0x20000104] = 0xCAFE0002;
    CHECK(b.transfer({{R_AP | R_A2, 0x20000100}, {R_AP | R_READ | R_A2 | R_A3, 0}, {DP_CTRL | R_READ, 0}, {R_AP | R_READ | R_A2 | R_A3, 0}, {DP_SELECT, 0}, {DP_IDCODE | R_READ, 0}}) == 19);
    CHECK(b.r(1) == 6 && b.r(2) == T_OK && b.r32(3) == 0xCAFE0001 && b.r32(7) == 0xF0000000 && b.r32(11) == 0xCAFE0002 && b.r32(15) == 0x0BC12477);
    CHECK(b.chip.conflicts == 0 && b.chip.floatingWrites == 0 && !b.chip.wdataErr && !b.chip.stickyErr);

    // ---- blocks: how memory is really read and written
    std::vector<uint8_t> w = {ID_TRANSFER_BLOCK, 0, 14, 0, R_AP | R_A2 | R_A3};
    uint32_t words[14];
    for (int i = 0; i < 14; i++) { words[i] = rnd() * 2654435761u; for (int k = 0; k < 4; k++) w.push_back((uint8_t)(words[i] >> (8 * k))); }
    b.transfer({{R_AP | R_A2, 0x20001000}});
    CHECK(b.raw(w) == 4 && b.r(1) == 14 && b.r(2) == 0 && b.r(3) == T_OK);
    for (int i = 0; i < 14; i++) CHECK(b.chip.mem[0x20001000 + 4 * i] == words[i]);
    b.transfer({{R_AP | R_A2, 0x20001000}});
    n0 = b.chip.log.size();
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 14, 0, R_AP | R_READ | R_A2 | R_A3}) == 60 && b.r(1) == 14 && b.r(3) == T_OK);
    for (int i = 0; i < 14; i++) CHECK(b.r32(4 + 4 * i) == words[i]);
    CHECK(b.chip.log.size() == n0 + 15 && b.chip.log.back() == 0xBD);
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 0, 0, R_AP | R_READ | R_A2 | R_A3}) == 4 && b.r(1) == 0 && b.r(3) == 0);
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 3, 0, DP_IDCODE | R_READ}) == 16 && b.r(1) == 3 && b.r32(4) == 0x0BC12477 && b.r32(12) == 0x0BC12477);
    // a message asking for more than fits gives what fits, and no more
    b.transfer({{R_AP | R_A2, 0x20001000}});
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 200, 0, R_AP | R_READ | R_A2 | R_A3}) == 64 && b.r(1) == 15 && b.r(3) == T_OK && b.r32(4) == words[0]);
    std::vector<uint8_t> many = {ID_TRANSFER, 0, 40};
    for (int i = 0; i < 40; i++) many.push_back(DP_IDCODE | R_READ);
    CHECK(b.raw(many) == 63 && b.r(1) == 15 && b.r32(59) == 0x0BC12477);
    CHECK(b.chip.conflicts == 0 && b.chip.floatingWrites == 0 && !b.chip.wdataErr);
  }

  // ---- a chip that says "wait"
  {
    Bench b;
    b.wake();
    b.raw({ID_TRANSFER_CONFIGURE, 0, 5, 0, 0, 0});
    CHECK(b.probe.waitRetry == 5 && b.probe.idleCycles == 0);
    b.chip.waits = 3;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(1) == 1 && b.r(2) == T_OK && b.r32(3) == 0x0BC12477 && b.chip.waits == 0);
    b.chip.waits = 20;
    size_t n0 = b.chip.log.size();
    CHECK(b.transfer({{DP_IDCODE | R_READ, 0}, {DP_CTRL | R_READ, 0}}) == 3 && b.r(1) == 0 && b.r(2) == T_WAIT);
    CHECK(b.chip.log.size() == n0 + 6 && b.chip.waits == 14);                        // the first try and five more
    b.chip.waits = 0;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.chip.conflicts == 0);                                  // and the line is still in step

    // a chip that wants the data part even then
    b.chip.alwaysData = true;
    b.raw({ID_SWD_CONFIGURE, 0x04});
    CHECK(b.probe.dataPhase && b.probe.turnaround == 1);
    b.chip.waits = 2;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.r32(3) == 0x0BC12477);
    b.chip.waits = 2;
    b.transfer({{DP_SELECT, 0x12345600}});
    CHECK(b.r(2) == T_OK && b.chip.select == 0x12345600 && b.chip.conflicts == 0 && b.chip.floatingWrites == 0);
    b.transfer({{DP_SELECT, 0}});

    // a stop from the computer ends a long wait
    b.chip.alwaysData = false;
    b.raw({ID_SWD_CONFIGURE, 0x00});
    b.raw({ID_TRANSFER_CONFIGURE, 0, 0xFF, 0xFF, 0, 0});
    b.chip.waits = 1000000;
    b.pins.abortAfter = 600;
    long before = b.pins.clocks;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(1) == 0 && b.r(2) == T_WAIT && b.pins.clocks - before < 700);
    b.chip.waits = 0;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && !b.probe.abortNow);
  }

  // ---- a chip that says "fault", and how it is cleared
  {
    Bench b;
    b.wake();
    b.transfer({{DP_SELECT, 0}, {R_AP, 0x23000012}, {R_AP | R_A2, 0x20000000}});
    b.chip.faultNext = true;
    CHECK(b.transfer({{DP_CTRL | R_READ, 0}, {R_AP | R_A2 | R_A3, 5}, {R_AP | R_A2 | R_A3, 6}}) == 7);
    CHECK(b.r(1) == 1 && b.r(2) == T_FAULT && b.chip.stickyErr && b.chip.mem.count(0x20000000) == 0);
    b.transfer({{R_AP | R_A2 | R_A3, 5}});
    CHECK(b.r(1) == 0 && b.r(2) == T_FAULT);                                         // it stays, until it is cleared
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK);                                                           // its number can still be read
    CHECK(b.raw({ID_WRITE_ABORT, 0, 0x1E, 0, 0, 0}) == 2 && b.r(1) == DAP_OK && !b.chip.stickyErr && b.chip.lastAbort == 0x1E);
    b.transfer({{R_AP | R_A2 | R_A3, 5}});
    CHECK(b.r(1) == 1 && b.r(2) == T_OK && b.chip.mem[0x20000000] == 5);
    b.chip.faultNext = true;
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 4, 0, R_AP | R_READ | R_A2 | R_A3}) == 4 && b.r(1) == 0 && b.r(3) == T_FAULT);
    b.raw({ID_WRITE_ABORT, 0, 0x1E, 0, 0, 0});
    CHECK(b.chip.conflicts == 0);
  }

  // ---- damaged data, and no chip at all
  {
    Bench b;
    b.wake();
    b.chip.badParity = true;
    b.transfer({{DP_IDCODE | R_READ, 0}, {DP_IDCODE | R_READ, 0}});
    CHECK(b.r(1) == 0 && b.r(2) == T_ERROR);
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK);

    b.chip.present = false;                                                          // the wire fell off
    long before = b.pins.clocks;
    CHECK(b.transfer({{DP_IDCODE | R_READ, 0}}) == 3 && b.r(1) == 0 && b.r(2) == T_NONE);
    CHECK(b.pins.clocks - before == 46 && b.pins.drive && b.pins.dout);              // a whole transfer is clocked, and the line ends high
    CHECK(b.raw({ID_TRANSFER_BLOCK, 0, 2, 0, R_AP | R_READ | R_A2 | R_A3}) == 4 && b.r(1) == 0 && b.r(3) == T_NONE);
    CHECK(b.probe.transfersBad >= 2 && b.probe.lastAnswer == T_NONE);
  }
  {
    Bench b;                                                                         // the first transfer after a reset must be "read your number"
    b.raw({ID_CONNECT, 1});
    b.ones(56); b.raw({ID_SWJ_SEQUENCE, 16, 0x9E, 0xE7}); b.ones(56); b.raw({ID_SWJ_SEQUENCE, 8, 0});
    b.transfer({{DP_CTRL | R_READ, 0}});
    CHECK(b.r(2) == T_NONE && b.chip.locked);
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_NONE);                                                         // and it stays silent until the next reset
    b.ones(56); b.raw({ID_SWJ_SEQUENCE, 8, 0});
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.r32(3) == 0x0BC12477);
    // a chip that was never told to use SWD gives nothing
    Bench c;
    c.raw({ID_CONNECT, 1});
    c.ones(56); c.raw({ID_SWJ_SEQUENCE, 8, 0});
    c.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(c.r(2) == T_NONE && !c.chip.swd);
    // a sequence of 256 bits is written as 0
    Bench d;
    d.raw({ID_CONNECT, 1});
    std::vector<uint8_t> s = {ID_SWJ_SEQUENCE, 0};
    for (int i = 0; i < 32; i++) s.push_back(0xFF);
    long before = d.pins.clocks;
    CHECK(d.raw(s) == 2 && d.r(1) == DAP_OK && d.pins.clocks - before == 256);
  }

  // ---- reading until a value shows
  {
    Bench b;
    b.wake();
    b.raw({ID_TRANSFER_CONFIGURE, 0, 10, 0, 8, 0});
    CHECK(b.probe.matchRetry == 8);
    b.chip.ctrlLag = 4;
    CHECK(b.transfer({{DP_CTRL, 0x50000000}, {DP_CTRL | R_MATCH_MASK, 0xA0000000}, {DP_CTRL | R_READ | R_MATCH_VALUE, 0xA0000000}}) == 3);
    CHECK(b.r(1) == 3 && b.r(2) == T_OK && b.probe.matchMask == 0xA0000000 && b.chip.ctrlLag == 0);
    b.raw({ID_TRANSFER_CONFIGURE, 0, 10, 0, 2, 0});
    b.chip.ctrlLag = 50;
    b.transfer({{DP_CTRL | R_READ | R_MATCH_VALUE, 0xA0000000}, {DP_IDCODE | R_READ, 0}});
    CHECK(b.r(1) == 0 && b.r(2) == (T_OK | T_MISMATCH) && b.chip.ctrlLag == 47);     // three tries, then it says so
    // through the access port, a value is matched too
    b.chip.ctrlLag = 0;
    b.transfer({{DP_SELECT, 0}, {R_AP, 0x23000002}, {R_AP | R_A2, 0x20000040}, {R_AP | R_A2 | R_A3, 0x00010001}, {DP_CTRL | R_MATCH_MASK, 0x00000001}});
    CHECK(b.transfer({{R_AP | R_READ | R_A2 | R_A3 | R_MATCH_VALUE, 1}}) == 3 && b.r(1) == 1 && b.r(2) == T_OK);
    b.transfer({{R_AP | R_READ | R_A2 | R_A3 | R_MATCH_VALUE, 0}});
    CHECK(b.r(1) == 0 && b.r(2) == (T_OK | T_MISMATCH) && b.chip.conflicts == 0);
  }

  // ---- other timings: more clocks between sender and receiver, and resting clocks after a transfer
  for (int turn = 2; turn <= 4; turn++) {
    Bench b;
    b.wake();
    b.chip.trn = turn;                                                               // a chip set up for a slower changeover
    b.raw({ID_SWD_CONFIGURE, (uint8_t)(turn - 1)});                                  // and the probe told so
    CHECK(b.probe.turnaround == turn && !b.probe.dataPhase);
    b.transfer({{DP_SELECT, 1}});
    long before = b.pins.clocks;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.r32(3) == 0x0BC12477 && b.pins.clocks - before == 44 + 2 * turn);
    b.transfer({{DP_CTRL | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.r32(3) == (uint32_t)(turn - 1) << 8);
    b.transfer({{DP_SELECT, 0}, {R_AP | R_A2, 0x20000000}, {R_AP | R_A2 | R_A3, 0xDEADBEEF}, {R_AP | R_A2, 0x20000000}, {R_AP | R_READ | R_A2 | R_A3, 0}});
    CHECK(b.r(1) == 5 && b.r(2) == T_OK && b.r32(3) == 0xDEADBEEF && b.chip.conflicts == 0 && b.chip.floatingWrites == 0 && !b.chip.wdataErr);
    b.chip.waits = 1;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.chip.conflicts == 0);
  }
  {
    Bench b;
    b.wake();
    b.raw({ID_TRANSFER_CONFIGURE, 8, 5, 0, 0, 0});
    int zeros = b.chip.idleZeros;
    long before = b.pins.clocks;
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK && b.chip.idleZeros - zeros == 8 && b.pins.clocks - before == 54 && b.pins.dout);
  }

  // ---- the reset wire, and the two wires set by hand
  {
    Bench b;
    b.raw({ID_CONNECT, 1});
    CHECK(b.raw({ID_SWJ_PINS, 0x00, 0x80, 0, 0, 0, 0}) == 2 && b.chip.resetLow && (b.r(1) & 0x80) == 0);
    CHECK(b.raw({ID_SWJ_PINS, 0x80, 0x80, 0x10, 0x27, 0, 0}) == 2 && !b.chip.resetLow && (b.r(1) & 0x80) && b.pins.waited == 0);
    CHECK(b.raw({ID_SWJ_PINS, 0x00, 0x03, 0, 0, 0, 0}) == 2 && !b.pins.clk && !b.pins.dout && (b.r(1) & 0x03) == 0);
    CHECK(b.raw({ID_SWJ_PINS, 0x03, 0x03, 0, 0, 0, 0}) == 2 && b.pins.clk && b.pins.dout && (b.r(1) & 0x83) == 0x83);
    CHECK(b.raw({ID_SWJ_PINS, 0x00, 0x00, 0, 0, 0, 0}) == 2 && (b.r(1) & 0x83) == 0x83 && b.r(1) == 0x83);   // nothing chosen: it only reads
    CHECK(b.raw({ID_SWJ_PINS, 0x00, 0x80, 0xFF, 0xFF, 0xFF, 0xFF}) == 2 && b.pins.waited == 0);              // the wait ends when the wire is there
  }

  // ---- free sequences: reading the chip's number by hand
  {
    Bench b;
    b.raw({ID_CONNECT, 1});
    b.ones(56); b.raw({ID_SWJ_SEQUENCE, 16, 0x9E, 0xE7}); b.ones(56); b.raw({ID_SWJ_SEQUENCE, 8, 0});
    // request out, 4 bits in (the changeover and the answer), 33 bits in (the number and its parity), 8 low bits out
    CHECK(b.raw({ID_SWD_SEQUENCE, 4, 8, 0xA5, 0x80 | 4, 0x80 | 33, 8, 0x00}) == 8);
    CHECK(b.r(1) == DAP_OK && b.r(2) == 0x03 && b.r32(3) == 0x0BC12477 && (b.r(7) & 1) == (Chip::parity32(0x0BC12477) ? 1 : 0));
    CHECK(b.chip.conflicts == 0 && b.pins.drive);
    b.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(b.r(2) == T_OK);                                                           // still in step afterwards
    CHECK(b.raw({ID_SWD_SEQUENCE, 1, 0x80 | 0}) == 10 && b.r(1) == DAP_OK);          // 0 means 64 bits
    CHECK(b.raw({ID_SWD_SEQUENCE, 9, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80}) == 2 && b.r(1) == DAP_ERROR);   // more than fits
    CHECK(b.raw({ID_SWD_SEQUENCE, 0}) == 2 && b.r(1) == DAP_OK);
  }

  // ---- finding a chip with no program on the computer
  {
    Bench b;
    uint32_t id = 0;
    CHECK(b.probe.identify(&id) == 1 && id == 0x0BC12477 && !b.probe.connected && !b.pins.on && b.chip.conflicts == 0);
    b.chip.idcode = 0x1BA01477;
    CHECK(b.probe.identify(&id) == 1 && id == 0x1BA01477);
    b.chip.present = false;
    id = 5;
    CHECK(b.probe.identify(&id) == 0 && id == 5);
    Bench p(true);                                                                   // a chip that sleeps, like the Pico
    CHECK(!p.chip.awake && !p.chip.selected);
    CHECK(p.wake() != 0x0BC12477 && p.r(2) == T_NONE);                               // the usual way gets no answer
    p.raw({ID_DISCONNECT});
    CHECK(p.probe.identify(&id) == 2 && id == 0x0BC12477 && p.chip.awake && p.chip.selected && p.chip.conflicts == 0 && p.chip.floatingWrites == 0);
    Bench q(true);                                                                   // the Pico 2 has another core number
    q.chip.coreId = 0x00040927; q.chip.idcode = 0x4C013477;
    CHECK(q.probe.identify(&id) == 2 && id == 0x4C013477);
    Bench x(true);                                                                   // a sleeper with a number we do not know stays silent
    x.chip.coreId = 0x12345678;
    CHECK(x.probe.identify(&id) == 0);
    // identify leaves the settings of a running session alone
    Bench k;
    k.wake();
    k.raw({ID_TRANSFER_CONFIGURE, 3, 7, 0, 0, 0});
    CHECK(k.probe.identify(&id) == 1 && k.probe.connected && k.probe.idleCycles == 3 && k.probe.turnaround == 1 && k.pins.on);
    CHECK(strstr(chipName(0x0BC12477), "Pico") && strstr(chipName(0x1BA01477), "Blue Pill") && strstr(chipName(0x2BA01477), "nRF52"));
    CHECK(strstr(chipName(0x12345477), "no name") && strstr(chipName(0xFFFFFFFF), "Check the wires") && strstr(chipName(0), "Check the wires"));
  }

  // ---- the way OpenOCD wakes a sleeping Pico: with free sequences for the part that gets no answer
  {
    Bench p(true);
    p.raw({ID_CONNECT, 1});
    p.raw({ID_SWJ_SEQUENCE, 8, 0xFF});
    p.raw({ID_SWJ_SEQUENCE, 128, 0x92, 0xF3, 0x09, 0x62, 0x95, 0x2D, 0x85, 0x86, 0xE9, 0xAF, 0xDD, 0xE3, 0xA2, 0x0E, 0xBC, 0x19});
    p.raw({ID_SWJ_SEQUENCE, 12, 0xA0, 0x01});
    CHECK(p.chip.awake && p.chip.swd);
    p.ones(56); p.raw({ID_SWJ_SEQUENCE, 8, 0});
    // request 0x99 out, 5 clocks in, 33 bits out: the core number 0x01002927 and its parity
    CHECK(p.raw({ID_SWD_SEQUENCE, 3, 8, 0x99, 0x80 | 5, 33, 0x27, 0x29, 0x00, 0x01, 0x00}) == 3 && p.r(1) == DAP_OK);
    CHECK(p.chip.selected);
    p.transfer({{DP_IDCODE | R_READ, 0}});
    CHECK(p.r(2) == T_OK && p.r32(3) == 0x0BC12477 && p.chip.conflicts == 0 && p.chip.floatingWrites == 0);
  }

  // ---- anything at all can arrive over USB. Nothing may be read or written outside the two messages
  {
    Bench b;
    b.wake();
    bool fenceWhole = true, lengthsFine = true;
    for (int round = 0; round < 6000; round++) {
      std::vector<uint8_t> m(PACKET);
      for (auto& v : m) v = (uint8_t)rnd();
      if (round % 3 == 0) m[0] = (uint8_t)(rnd() % 0x20);                            // mostly real commands
      if (round % 3 == 1) { static const uint8_t ids[] = {ID_TRANSFER, ID_TRANSFER_BLOCK, ID_SWD_SEQUENCE, ID_SWJ_SEQUENCE, ID_SWJ_PINS}; m[0] = ids[rnd() % 5]; }
      if (m[0] == ID_SWJ_PINS) m[3] = m[4] = m[5] = m[6] = 0;                         // no long waits in a test
      if (m[0] == ID_TRANSFER_CONFIGURE) { m[3] = 0; m[5] = 0; }
      if (round % 7 == 0) b.chip.present = !b.chip.present;
      int n = b.raw(m);
      if (n == -1) fenceWhole = false;
      if (n < 0 || n > PACKET) lengthsFine = false;
      if (round % 50 == 0) b.raw({ID_CONNECT, 1});
    }
    CHECK(fenceWhole);
    CHECK(lengthsFine);
    b.chip.present = true;                                                           // after all that, a clean start still works
    b.raw({ID_DISCONNECT});
    b.raw({ID_SWD_CONFIGURE, 0});
    b.raw({ID_TRANSFER_CONFIGURE, 0, 100, 0, 0, 0});
    b.chip.waits = 0; b.chip.stickyErr = false; b.chip.select = 0;
    CHECK(b.wake() == 0x0BC12477);
  }

  if (failed) { printf("dap: %d of %d checks FAILED\n", failed, checks); return 1; }
  printf("dap: all %d checks passed\n", checks);
  return 0;
}
