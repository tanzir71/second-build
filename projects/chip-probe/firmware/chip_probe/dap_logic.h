// The rules of Chip Probe: the commands a computer sends (CMSIS-DAP), and the two-wire
// protocol to the chip (SWD). No Arduino in here, so a computer can test every line.
//
// Written from the public descriptions of CMSIS-DAP and of the Arm Debug Interface.
#pragma once
#include <stdint.h>
#include <string.h>

namespace dap {

// ---- the commands a computer can send, by their first byte
const uint8_t ID_INFO = 0x00, ID_HOST_STATUS = 0x01, ID_CONNECT = 0x02, ID_DISCONNECT = 0x03,
              ID_TRANSFER_CONFIGURE = 0x04, ID_TRANSFER = 0x05, ID_TRANSFER_BLOCK = 0x06, ID_TRANSFER_ABORT = 0x07,
              ID_WRITE_ABORT = 0x08, ID_DELAY = 0x09, ID_RESET_TARGET = 0x0A,
              ID_SWJ_PINS = 0x10, ID_SWJ_CLOCK = 0x11, ID_SWJ_SEQUENCE = 0x12, ID_SWD_CONFIGURE = 0x13,
              ID_SWD_SEQUENCE = 0x1D, ID_INVALID = 0xFF;

const uint8_t DAP_OK = 0x00, DAP_ERROR = 0xFF;

// ---- what a chip answers to one transfer
const uint8_t T_OK = 1, T_WAIT = 2, T_FAULT = 4;      // the three answers of the chip
const uint8_t T_NONE = 7;                             // nobody pulled the line low: no chip, or no power
const uint8_t T_ERROR = 8;                            // the data arrived damaged
const uint8_t T_MISMATCH = 16;                        // the value never became the one that was asked for

// ---- one request to the chip, as a computer writes it
const uint8_t R_AP = 1, R_READ = 2, R_A2 = 4, R_A3 = 8, R_MATCH_VALUE = 16, R_MATCH_MASK = 32;
const uint8_t DP_ABORT = 0x00, DP_IDCODE = 0x00, DP_CTRL = 0x04, DP_SELECT = 0x08, DP_RDBUFF = 0x0C, DP_TARGETSEL = 0x0C;

const int PACKET = 64;                // every message over USB is this long
const int MAX_READS = (PACKET - 3) / 4;
const uint32_t DEFAULT_CLOCK = 1000000;

// What a program on the computer can ask about the probe.
struct Names {
  const char* vendor;
  const char* product;
  const char* serial;
  const char* firmware;
};

inline uint32_t get32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
inline void put32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

// The byte that starts a transfer on the wire: start, the four request bits, their parity, stop, park.
inline uint8_t requestByte(uint8_t request) {
  uint8_t four = request & 0x0F;
  uint8_t parity = (four ^ (four >> 1) ^ (four >> 2) ^ (four >> 3)) & 1;
  return (uint8_t)(0x81 | (four << 1) | (parity << 5));
}

// What we know about a chip from the first number it gives.
inline const char* chipName(uint32_t id) {
  switch (id) {
    case 0x0BC12477: return "Arm Cortex-M0+, as in the Raspberry Pi Pico";
    case 0x0BB11477: return "Arm Cortex-M0, as in STM32F0 and nRF51 boards";
    case 0x0BC11477: return "Arm Cortex-M0+, as in STM32G0, STM32L0 and SAMD21 boards";
    case 0x1BA01477: return "Arm Cortex-M3, as in the STM32F103 \"Blue Pill\"";
    case 0x2BA01477: return "Arm Cortex-M3 or M4, as in STM32F4 and nRF52 boards";
    case 0x4BA00477: return "Arm Cortex-M3 or M4, with the older JTAG port as well";
    case 0x6BA02477: return "Arm Cortex-M7 or M33";
    case 0x0BE12477: return "Arm Cortex-M33, as in the Raspberry Pi Pico 2 and nRF91";
    case 0x4C013477: return "Arm Cortex-M33, as in the Raspberry Pi Pico 2";
  }
  return ((id & 0xFFF) == 0x477) ? "an Arm chip we have no name for" : "not a number an Arm chip gives. Check the wires";
}

// `Pins` is the hardware. It has to offer:
//   clock(bool) data(bool) dataOut(bool) dataIn()        the two wires
//   reset(bool) resetIn()                                the reset wire: false pulls it low, true lets it go
//   half()                                               wait half a clock
//   setClock(hz) waitUs(us) power(bool)                  speed, a pause, and pins on or off
template <class Pins>
class Probe {
 public:
  Pins& pins;
  Names names;
  bool connected = false;       // a program asked for the wires
  bool hostConnected = false;   // what the program says about itself, for the light
  bool hostRunning = false;
  uint8_t turnaround = 1;       // clocks between sender and receiver changing over
  bool dataPhase = false;       // clock the data out even when the chip says wait
  uint8_t idleCycles = 0;
  uint16_t waitRetry = 100;
  uint16_t matchRetry = 0;
  uint32_t matchMask = 0xFFFFFFFF;
  uint32_t clockHz = DEFAULT_CLOCK;
  volatile bool abortNow = false;
  uint32_t transfersOk = 0, transfersBad = 0;
  uint8_t lastAnswer = 0;

  Probe(Pins& p, const Names& n) : pins(p), names(n) {}

  // ---- the wire, one bit at a time
  void writeBit(bool b) { pins.data(b); pins.clock(false); pins.half(); pins.clock(true); pins.half(); }
  bool readBit() { pins.clock(false); pins.half(); bool b = pins.dataIn(); pins.clock(true); pins.half(); return b; }
  void cycle() { pins.clock(false); pins.half(); pins.clock(true); pins.half(); }
  void cycles(int n) { while (n-- > 0) cycle(); }

  void writeBits(uint32_t value, int n) { for (int i = 0; i < n; i++) writeBit((value >> i) & 1); }

  // Bits out, lowest bit of each byte first. This is how the long wake-up sequences are sent.
  void sequence(const uint8_t* data, int bits) {
    pins.dataOut(true);
    for (int i = 0; i < bits; i++) writeBit((data[i / 8] >> (i % 8)) & 1);
  }

  void wiresOn() {
    pins.power(true);
    pins.reset(true);
    pins.clock(true);
    pins.data(true);
    pins.dataOut(true);
    connected = true;
  }
  void wiresOff() {
    pins.dataOut(false);
    pins.reset(true);
    pins.power(false);
    connected = false;
  }

  // One transfer. `request` uses the R_ bits. For a write, *data is sent. For a read, *data is filled when data is not null.
  uint8_t transfer(uint8_t request, uint32_t* data) {
    bool read = (request & R_READ) != 0;
    pins.dataOut(true);
    writeBits(requestByte(request), 8);
    pins.dataOut(false);
    cycles(turnaround);
    uint8_t ack = 0;
    for (int i = 0; i < 3; i++) ack |= (uint8_t)((readBit() ? 1 : 0) << i);

    if (ack == T_OK) {
      if (read) {
        uint32_t value = 0;
        bool parity = false;
        for (int i = 0; i < 32; i++) {
          bool b = readBit();
          if (b) value |= (uint32_t)1 << i;
          parity ^= b;
        }
        bool sent = readBit();
        cycles(turnaround);
        pins.dataOut(true);
        if (parity != sent) ack = T_ERROR;
        if (data) *data = value;
      } else {
        cycles(turnaround);
        pins.dataOut(true);
        uint32_t value = data ? *data : 0;
        bool parity = false;
        for (int i = 0; i < 32; i++) {
          bool b = (value >> i) & 1;
          writeBit(b);
          parity ^= b;
        }
        writeBit(parity);
      }
      if (idleCycles) {
        pins.data(false);
        cycles(idleCycles);
      }
      pins.data(true);
    } else if (ack == T_WAIT || ack == T_FAULT) {
      if (dataPhase && read) cycles(33);
      cycles(turnaround);
      pins.dataOut(true);
      if (dataPhase && !read) {
        pins.data(false);
        cycles(33);
      }
      pins.data(true);
    } else {
      // No answer, or a broken one. Clock a whole data part with the line let go, so both ends agree where it stops.
      cycles(turnaround + 33);
      pins.dataOut(true);
      pins.data(true);
    }
    lastAnswer = ack;
    if (ack == T_OK) transfersOk++; else if (ack != T_WAIT) transfersBad++;
    return ack;
  }

  // The same, and again while the chip says wait.
  uint8_t transferRetry(uint8_t request, uint32_t* data) {
    uint32_t tries = waitRetry;
    uint8_t ack;
    do {
      ack = transfer(request, data);
    } while (ack == T_WAIT && tries-- > 0 && !abortNow);
    return ack;
  }

  // ---- finding a chip without any program on the computer
  // 0: no chip. 1: found the usual way. 2: found the way the Raspberry Pi Pico needs.
  int identify(uint32_t* id) {
    static const uint8_t ONES[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t TO_SWD[2] = {0x9E, 0xE7};
    static const uint8_t ZERO[1] = {0};
    static const uint8_t ALERT[16] = {0x92, 0xF3, 0x09, 0x62, 0x95, 0x2D, 0x85, 0x86, 0xE9, 0xAF, 0xDD, 0xE3, 0xA2, 0x0E, 0xBC, 0x19};
    static const uint8_t ACTIVATE[2] = {0xA0, 0x01};          // four low bits, then the code 0x1A
    uint8_t keepTurn = turnaround, keepIdle = idleCycles;
    bool keepPhase = dataPhase, was = connected;
    turnaround = 1; idleCycles = 2; dataPhase = false;
    wiresOn();
    int found = 0;
    uint32_t value = 0;

    sequence(ONES, 56);
    sequence(TO_SWD, 16);
    sequence(ONES, 56);
    sequence(ZERO, 8);
    if (transfer(DP_IDCODE | R_READ, &value) == T_OK) found = 1;

    if (!found) {                                           // a chip that sleeps until it hears its wake-up call
      static const uint32_t CORES[2] = {0x01002927, 0x00040927};   // the first core of the Pico, and of the Pico 2
      for (int k = 0; k < 2 && !found; k++) {
        sequence(ONES, 8);
        sequence(ALERT, 128);
        sequence(ACTIVATE, 12);
        sequence(ONES, 56);
        sequence(ZERO, 8);
        // say which core we mean. The chip gives no answer to this one, by design.
        writeBits(requestByte(DP_TARGETSEL), 8);
        pins.dataOut(false);
        cycles(5);
        pins.dataOut(true);
        uint32_t core = CORES[k];
        bool parity = false;
        for (int i = 0; i < 32; i++) parity ^= ((core >> i) & 1) != 0;
        writeBits(core, 32);
        writeBit(parity);
        sequence(ZERO, 8);
        if (transfer(DP_IDCODE | R_READ, &value) == T_OK) found = 2;
      }
    }
    turnaround = keepTurn; idleCycles = keepIdle; dataPhase = keepPhase;
    if (!was) wiresOff();
    if (found && id) *id = value;
    return found;
  }

  // ---- one command from the computer. Returns how many bytes of the answer are used, 0 for no answer.
  // `in` and `out` are PACKET bytes long. Nothing outside them is touched, whatever the command says.
  int process(const uint8_t* in, uint8_t* out) {
    memset(out, 0, PACKET);
    out[0] = in[0];
    switch (in[0]) {
      case ID_INFO: return info(in[1], out);
      case ID_HOST_STATUS:
        if (in[1] == 0) hostConnected = (in[2] & 1) != 0;
        if (in[1] == 1) hostRunning = (in[2] & 1) != 0;
        out[1] = DAP_OK;
        return 2;
      case ID_CONNECT:
        if (in[1] == 0 || in[1] == 1) {
          wiresOn();
          out[1] = 1;                       // 1 means SWD
        } else {
          out[1] = 0;                       // JTAG: this probe does not have it
        }
        return 2;
      case ID_DISCONNECT:
        wiresOff();
        out[1] = DAP_OK;
        return 2;
      case ID_TRANSFER_CONFIGURE:
        idleCycles = in[1];
        waitRetry = (uint16_t)(in[2] | (in[3] << 8));
        matchRetry = (uint16_t)(in[4] | (in[5] << 8));
        out[1] = DAP_OK;
        return 2;
      case ID_TRANSFER: return transfers(in, out);
      case ID_TRANSFER_BLOCK: return block(in, out);
      case ID_TRANSFER_ABORT:
        abortNow = true;
        return 0;
      case ID_WRITE_ABORT: {
        if (!connected) { out[1] = DAP_ERROR; return 2; }
        uint32_t value = get32(in + 2);
        transfer(DP_ABORT, &value);
        out[1] = DAP_OK;
        return 2;
      }
      case ID_DELAY:
        pins.waitUs((uint32_t)(in[1] | (in[2] << 8)));
        out[1] = DAP_OK;
        return 2;
      case ID_RESET_TARGET:
        out[1] = DAP_OK;
        out[2] = 0;                         // no special reset for any one chip
        return 3;
      case ID_SWJ_PINS: return swjPins(in, out);
      case ID_SWJ_CLOCK: {
        uint32_t hz = get32(in + 1);
        if (hz == 0) { out[1] = DAP_ERROR; return 2; }
        clockHz = hz;
        pins.setClock(hz);
        out[1] = DAP_OK;
        return 2;
      }
      case ID_SWJ_SEQUENCE: {
        int bits = in[1] ? in[1] : 256;
        if (bits > (PACKET - 2) * 8) { out[1] = DAP_ERROR; return 2; }
        if (connected) sequence(in + 2, bits);
        out[1] = connected ? DAP_OK : DAP_ERROR;
        return 2;
      }
      case ID_SWD_CONFIGURE:
        turnaround = (uint8_t)((in[1] & 3) + 1);
        dataPhase = (in[1] & 4) != 0;
        out[1] = DAP_OK;
        return 2;
      case ID_SWD_SEQUENCE: return swdSequence(in, out);
    }
    out[0] = ID_INVALID;
    return 1;
  }

 private:
  int text(const char* s, uint8_t* out) {
    size_t n = s ? strlen(s) : 0;
    if (n == 0) { out[1] = 0; return 2; }
    if (n > (size_t)PACKET - 3) n = PACKET - 3;
    memcpy(out + 2, s, n);
    out[2 + n] = 0;
    out[1] = (uint8_t)(n + 1);
    return (int)(3 + n);
  }

  int info(uint8_t what, uint8_t* out) {
    switch (what) {
      case 0x01: return text(names.vendor, out);
      case 0x02: return text(names.product, out);
      case 0x03: return text(names.serial, out);
      case 0x04: return text("1.2.0", out);            // the version of the command set
      case 0x09: return text(names.firmware, out);
      case 0xF0: out[1] = 1; out[2] = 0x01; return 3;   // what it can do: SWD, and nothing else
      case 0xFD: out[1] = 4; return 6;                  // no trace buffer
      case 0xFE: out[1] = 1; out[2] = 1; return 3;      // one command at a time
      case 0xFF: out[1] = 2; out[2] = PACKET; out[3] = 0; return 4;
    }
    out[1] = 0;
    return 2;
  }

  int swjPins(const uint8_t* in, uint8_t* out) {
    uint8_t value = in[1], select = in[2];
    uint32_t wait = get32(in + 3);
    if (select & 0x01) { pins.clock((value & 0x01) != 0); clockHigh = (value & 0x01) != 0; }
    if (select & 0x02) { pins.data((value & 0x02) != 0); if (connected) pins.dataOut(true); }
    if (select & 0x80) pins.reset((value & 0x80) != 0);
    if (wait > 3000000) wait = 3000000;
    for (uint32_t waited = 0; waited < wait; waited += 100) {
      bool there = true;
      if ((select & 0x02) && pins.dataIn() != ((value & 0x02) != 0)) there = false;
      if ((select & 0x80) && pins.resetIn() != ((value & 0x80) != 0)) there = false;
      if (there) break;
      pins.waitUs(100);
    }
    out[1] = (uint8_t)((clockHigh ? 0x01 : 0) | (pins.dataIn() ? 0x02 : 0) | (pins.resetIn() ? 0x80 : 0));
    return 2;
  }

  int swdSequence(const uint8_t* in, uint8_t* out) {
    int count = in[1], at = 2, to = 2;
    if (!connected) { out[1] = DAP_ERROR; return 2; }
    for (int k = 0; k < count; k++) {
      if (at >= PACKET) { out[1] = DAP_ERROR; return 2; }
      uint8_t info = in[at++];
      int bits = info & 0x3F;
      if (bits == 0) bits = 64;
      int bytes = (bits + 7) / 8;
      if (info & 0x80) {                                    // the chip speaks
        if (to + bytes > PACKET) { out[1] = DAP_ERROR; return 2; }
        pins.dataOut(false);
        for (int i = 0; i < bits; i++) if (readBit()) out[to + i / 8] |= (uint8_t)(1 << (i % 8));
        to += bytes;
      } else {                                              // the probe speaks
        if (at + bytes > PACKET) { out[1] = DAP_ERROR; return 2; }
        pins.dataOut(true);
        for (int i = 0; i < bits; i++) writeBit((in[at + i / 8] >> (i % 8)) & 1);
        at += bytes;
      }
    }
    pins.dataOut(true);
    out[1] = DAP_OK;
    return to;
  }

  // A list of transfers. A read through the access port gives its value one transfer late, so the list is
  // worked through with one read "in the post", and a last read of the buffer fetches what is still owed.
  int transfers(const uint8_t* in, uint8_t* out) {
    int count = in[2], at = 3, to = 3, done = 0;
    uint8_t answer = 0;
    bool posted = false, checkWrite = false;
    uint32_t data = 0;
    abortNow = false;
    if (!connected) return 3;

    for (int k = 0; k < count; k++) {
      if (at >= PACKET) break;
      uint8_t request = in[at++];
      if (request & R_READ) {
        if (posted) {                                         // fetch what the last read left in the post
          if (to + 4 > PACKET) break;
          if ((request & (R_AP | R_MATCH_VALUE)) == R_AP) {
            answer = transferRetry(request, &data);           // this read posts the next one at the same time
          } else {
            answer = transferRetry(DP_RDBUFF | R_READ, &data);
            posted = false;
          }
          if (answer != T_OK) break;
          put32(out + to, data);
          to += 4;
        }
        if (request & R_MATCH_VALUE) {                        // read until the value is the one asked for
          if (at + 4 > PACKET) break;
          uint32_t want = get32(in + at);
          at += 4;
          uint32_t tries = matchRetry;
          if (request & R_AP) {
            answer = transferRetry(request, nullptr);
            if (answer != T_OK) break;
          }
          do {
            answer = transferRetry(request, &data);
          } while (answer == T_OK && (data & matchMask) != want && tries-- > 0 && !abortNow);
          if ((data & matchMask) != want) answer |= T_MISMATCH;
          if (answer != T_OK) break;
        } else if (request & R_AP) {
          if (!posted) {
            answer = transferRetry(request, nullptr);
            if (answer != T_OK) break;
            posted = true;
          }
        } else {
          if (to + 4 > PACKET) break;
          answer = transferRetry(request, &data);
          if (answer != T_OK) break;
          put32(out + to, data);
          to += 4;
        }
        checkWrite = false;
      } else {
        if (posted) {
          if (to + 4 > PACKET) break;
          answer = transferRetry(DP_RDBUFF | R_READ, &data);
          if (answer != T_OK) break;
          put32(out + to, data);
          to += 4;
          posted = false;
        }
        if (at + 4 > PACKET) break;
        data = get32(in + at);
        at += 4;
        if (request & R_MATCH_MASK) {
          matchMask = data;
          answer = T_OK;
        } else {
          answer = transferRetry(request, &data);
          if (answer != T_OK) break;
          checkWrite = true;
        }
      }
      done++;
      if (abortNow) break;
    }

    if (answer == T_OK) {
      if (posted) {
        if (to + 4 <= PACKET) {
          answer = transferRetry(DP_RDBUFF | R_READ, &data);
          if (answer == T_OK) {
            put32(out + to, data);
            to += 4;
          }
        }
      } else if (checkWrite) {
        answer = transferRetry(DP_RDBUFF | R_READ, nullptr);  // a write is only known to have worked after the next transfer
      }
    }
    out[1] = (uint8_t)done;
    out[2] = answer;
    return to;
  }

  // The same register many times: how memory is read and written.
  int block(const uint8_t* in, uint8_t* out) {
    int count = in[2] | (in[3] << 8), done = 0, to = 4;
    uint8_t request = in[4], answer = 0;
    uint32_t data = 0;
    abortNow = false;
    if (!connected || count == 0) return 4;

    if (request & R_READ) {
      if (count > (PACKET - 4) / 4) count = (PACKET - 4) / 4;
      bool ap = (request & R_AP) != 0;
      if (ap) answer = transferRetry(request, nullptr);
      if (!ap || answer == T_OK) {
        for (int k = 0; k < count; k++) {
          uint8_t now = (ap && k == count - 1) ? (uint8_t)(DP_RDBUFF | R_READ) : request;
          answer = transferRetry(now, &data);
          if (answer != T_OK) break;
          put32(out + to, data);
          to += 4;
          done++;
        }
      }
    } else {
      if (count > (PACKET - 5) / 4) count = (PACKET - 5) / 4;
      int at = 5;
      for (int k = 0; k < count; k++) {
        data = get32(in + at);
        at += 4;
        answer = transferRetry(request, &data);
        if (answer != T_OK) break;
        done++;
      }
      if (answer == T_OK) answer = transferRetry(DP_RDBUFF | R_READ, nullptr);
    }
    out[1] = (uint8_t)done;
    out[2] = (uint8_t)(done >> 8);
    out[3] = answer;
    return to;
  }

  bool clockHigh = true;
};

}  // namespace dap
