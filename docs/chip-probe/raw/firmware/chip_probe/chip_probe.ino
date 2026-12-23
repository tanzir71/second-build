// Chip Probe: an ESP32-S3 board as a debug probe.
// A program on your computer (OpenOCD, pyOCD, probe-rs) talks to it over USB, and it talks to
// another chip over two wires (SWD). So you can put programs on that chip, stop it, and look inside.
// It is also a USB serial port for the same chip.
//
// Arduino IDE: board "ESP32S3 Dev Module", Tools > USB Mode > "USB-OTG (TinyUSB)".
// Upload through the socket marked UART. Use the socket marked USB afterwards.
#include <Arduino.h>
#include "USB.h"
#include "USBHID.h"
#include "USBCDC.h"
#include "soc/gpio_struct.h"
#include <xtensa/hal.h>
#include "config.h"
#include "dap_logic.h"

#if ARDUINO_USB_MODE
#error "Set Tools > USB Mode to USB-OTG (TinyUSB), then upload again."
#endif
#if PIN_SWCLK > 31 || PIN_SWDIO > 31
#error "SWCLK and SWDIO have to be on GPIO 0 to 31."
#endif

#define VERSION "0.1"

// ---------------------------------------------------------------- the wires to the chip
struct Wires {
  static const uint32_t CLK = 1u << PIN_SWCLK, DIO = 1u << PIN_SWDIO;
  uint32_t cpuHz = 240000000, halfCycles = 120, hz = dap::DEFAULT_CLOCK;
  bool on = false;

  inline void clock(bool high) { if (high) GPIO.out_w1ts = CLK; else GPIO.out_w1tc = CLK; }
  inline void data(bool high) { if (high) GPIO.out_w1ts = DIO; else GPIO.out_w1tc = DIO; }
  inline void dataOut(bool out) { if (out) GPIO.enable_w1ts = DIO; else GPIO.enable_w1tc = DIO; }
  inline bool dataIn() { return (GPIO.in >> PIN_SWDIO) & 1; }
  inline void half() {
    uint32_t start = xthal_get_ccount();
    while ((uint32_t)(xthal_get_ccount() - start) < halfCycles) {}
  }
  void reset(bool high) { if (on) digitalWrite(PIN_RESET, high ? HIGH : LOW); }
  bool resetIn() { return digitalRead(PIN_RESET) == HIGH; }
  void waitUs(uint32_t us) { delayMicroseconds(us); }
  void setClock(uint32_t wanted) {
    if (wanted > MAX_CLOCK_HZ) wanted = MAX_CLOCK_HZ;
    if (wanted < 100) wanted = 100;
    hz = wanted;
    halfCycles = cpuHz / 2 / wanted;
  }
  // On: the probe holds the wires. Off: it lets go of all three, so the chip runs as if nothing were joined.
  void power(bool want) {
    if (want == on) return;
    if (want) {
      digitalWrite(PIN_SWCLK, HIGH);
      digitalWrite(PIN_SWDIO, HIGH);
      digitalWrite(PIN_RESET, HIGH);
      pinMode(PIN_SWCLK, OUTPUT);
      pinMode(PIN_SWDIO, OUTPUT | PULLUP);                    // it listens on this pin too
      pinMode(PIN_RESET, OUTPUT | OPEN_DRAIN | PULLUP);       // it only ever pulls reset low, never pushes it high
    } else {
      pinMode(PIN_SWCLK, INPUT);
      pinMode(PIN_SWDIO, INPUT);
      pinMode(PIN_RESET, INPUT);
    }
    on = want;
  }
};

static Wires wires;
static char serialNumber[13];
static dap::Probe<Wires> probe(wires, {"Second Build", USB_NAME, serialNumber, VERSION});

// ---------------------------------------------------------------- USB: the probe, and the serial port
static const uint8_t REPORT[] = {
    0x06, 0x00, 0xFF,  // a use of our own
    0x09, 0x01, 0xA1, 0x01,
    0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08,
    0x95, 0x40, 0x09, 0x01, 0x81, 0x02,  // 64 bytes to the computer
    0x95, 0x40, 0x09, 0x01, 0x91, 0x02,  // 64 bytes from the computer
    0xC0};

static QueueHandle_t inbox;
static volatile uint32_t dropped = 0;

class ProbeHid : public USBHIDDevice {
 public:
  USBHID hid;
  ProbeHid() {
    static bool added = false;
    if (!added) { added = true; hid.addDevice(this, sizeof(REPORT)); }
  }
  void begin() { hid.begin(); }
  uint16_t _onGetDescriptor(uint8_t *to) override { memcpy(to, REPORT, sizeof(REPORT)); return sizeof(REPORT); }
  void _onOutput(uint8_t, const uint8_t *data, uint16_t len) override {
    uint8_t message[dap::PACKET] = {0};
    memcpy(message, data, len > dap::PACKET ? dap::PACKET : len);
    if (message[0] == dap::ID_TRANSFER_ABORT) { probe.abortNow = true; return; }   // has to get through while a transfer runs
    if (xQueueSend(inbox, message, 0) != pdTRUE) dropped++;
  }
  bool send(const uint8_t *message) { return hid.SendReport(0, message, dap::PACKET, 200); }
};

static ProbeHid hid;
USBCDC USBSerial;
static volatile uint32_t wantBaud = UART_BAUD;
static uint32_t baud = UART_BAUD;
static volatile bool usbUp = false;
static uint32_t answered = 0, sendFailed = 0;

static void onUsb(void *, esp_event_base_t base, int32_t id, void *data) {
  if (base == ARDUINO_USB_EVENTS) {
    if (id == ARDUINO_USB_STARTED_EVENT || id == ARDUINO_USB_RESUME_EVENT) usbUp = true;
    if (id == ARDUINO_USB_STOPPED_EVENT || id == ARDUINO_USB_SUSPEND_EVENT) usbUp = false;
  } else if (base == ARDUINO_USB_CDC_EVENTS && id == ARDUINO_USB_CDC_LINE_CODING_EVENT) {
    uint32_t rate = ((arduino_usb_cdc_event_data_t *)data)->line_coding.bit_rate;
    if (rate >= 300 && rate <= 2000000) wantBaud = rate;
  }
}

// Bytes both ways between the USB serial port and the two serial pins.
static void bridge() {
  if (wantBaud != baud) { baud = wantBaud; Serial1.updateBaudRate(baud); }
  uint8_t bytes[128];
  int n = USBSerial.available();
  if (n > 0) {
    n = USBSerial.read(bytes, n > (int)sizeof(bytes) ? sizeof(bytes) : n);
    if (n > 0) Serial1.write(bytes, n);
  }
  n = Serial1.available();
  if (n > 0) {
    n = Serial1.read(bytes, n > (int)sizeof(bytes) ? sizeof(bytes) : n);
    if (n > 0) { USBSerial.write(bytes, n); USBSerial.flush(); }
  }
}

// ---------------------------------------------------------------- the light, and the words over the UART socket
static void light() {
  static int shown = -1;
  int now = !usbUp ? 0 : !probe.connected ? 1 : (probe.lastAnswer == dap::T_OK || probe.lastAnswer == dap::T_WAIT) ? 2 : 3;
  if (now == shown) return;
  shown = now;
  static const uint8_t colours[4][3] = {{0, 0, 0}, {0, 0, 12}, {0, 14, 0}, {16, 0, 0}};   // off, blue, green, red
  neopixelWrite(PIN_RGB, colours[now][0], colours[now][1], colours[now][2]);
}

static void status() {
  Serial.printf("Chip Probe %s\n", VERSION);
  Serial.printf("USB socket: %s\n", usbUp ? "joined to a computer" : "NOT joined. Put a cable in the socket marked USB");
  Serial.printf("A program on the computer: %s\n", probe.connected ? "is using the probe" : "none right now");
  Serial.printf("Clock: %u a second. Messages answered: %u\n", (unsigned)wires.hz, (unsigned)answered);
  Serial.printf("Transfers: %u fine, %u without a good answer\n", (unsigned)probe.transfersOk, (unsigned)probe.transfersBad);
  Serial.printf("Serial pins: %u baud\n", (unsigned)baud);
  if (dropped || sendFailed) Serial.printf("Lost: %u messages in, %u answers out\n", (unsigned)dropped, (unsigned)sendFailed);
  Serial.println("Type look to search for a chip on the wires.");
}

static void look() {
  if (probe.connected) {
    Serial.println("A program on the computer is using the probe. Close it first, then type look again.");
    return;
  }
  uint32_t keep = wires.hz, id = 0;
  wires.setClock(100000);                                    // slow: kind to long wires
  int how = probe.identify(&id);
  wires.setClock(keep);
  if (!how) {
    Serial.println("No chip answered.");
    Serial.println("Check: GND to GND, pin 4 to SWCLK, pin 5 to SWDIO, and that the chip has power.");
    return;
  }
  Serial.printf("Found a chip. Its number is 0x%08X: %s.\n", (unsigned)id, dap::chipName(id));
  if (how == 2) Serial.println("It was asleep and woke up when called, the way a Raspberry Pi Pico does.");
}

static void console() {
  static char line[24];
  static size_t n = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (n < sizeof(line) - 1) line[n++] = c; continue; }
    line[n] = 0;
    n = 0;
    if (!strcmp(line, "status")) status();
    else if (!strcmp(line, "look")) look();
    else if (line[0]) Serial.println("Commands: status, look");
  }
}

void setup() {
  Serial.begin(115200);
  wires.cpuHz = (uint32_t)getCpuFrequencyMhz() * 1000000u;
  wires.setClock(dap::DEFAULT_CLOCK);
  pinMode(PIN_SWCLK, INPUT);
  pinMode(PIN_SWDIO, INPUT);
  pinMode(PIN_RESET, INPUT);
  snprintf(serialNumber, sizeof(serialNumber), "%012llX", (unsigned long long)ESP.getEfuseMac());
  inbox = xQueueCreate(4, dap::PACKET);

  Serial1.begin(UART_BAUD, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
  USB.productName(USB_NAME);
  USB.manufacturerName("Second Build");
  USB.serialNumber(serialNumber);
  USB.onEvent(onUsb);
  USBSerial.onEvent(onUsb);
  USBSerial.begin();
  hid.begin();
  USB.begin();

  Serial.println();
  status();
}

void loop() {
  uint8_t in[dap::PACKET], out[dap::PACKET];
  if (xQueueReceive(inbox, in, 1) == pdTRUE) {
    if (probe.process(in, out) > 0) {
      if (hid.send(out)) answered++; else sendFailed++;
    }
  }
  bridge();
  light();
  console();
}
