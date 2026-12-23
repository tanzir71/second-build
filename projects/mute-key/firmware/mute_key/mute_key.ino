// Mute Key: a Raspberry Pi Pico as one key for your meetings.
// The computer sees a keyboard. The small white button on the board sends a shortcut:
// one press, two presses and a long hold each send their own. You choose the shortcuts.
//
// Arduino IDE: Boards Manager > "Arduino Mbed OS RP2040 Boards", then board "Raspberry Pi Pico".
// Or put mute_key.uf2 on the board with no Arduino at all. The guide says how.
#include <Arduino.h>
#include "PluggableUSBHID.h"
#include "usb_phy_api.h"
#include "FlashIAP.h"
#include "hardware/address_mapped.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"
#include "hardware/sync.h"
#include "config.h"
#include "mute_logic.h"

#define VERSION "0.1"

// ---------------------------------------------------------------- USB: a keyboard with media keys
class KeyHid : public arduino::USBHID {
 public:
  KeyHid() : arduino::USBHID(get_usb_phy(), 0, mutekey::REPORT_MAX, 0x2e8a, 0x00c0, 1) {}

 protected:
  const uint8_t* report_desc() override {
    reportLength = sizeof(mutekey::REPORT_DESC);
    return mutekey::REPORT_DESC;
  }
};

static KeyHid hid;

// ---------------------------------------------------------------- the button
// The white button (BOOTSEL) shares a pin with the flash chip. To read it, the flash is let go of
// for a moment. So this runs from RAM, with everything else stopped, for a few millionths of a second.
static bool __attribute__((noinline, section(".time_critical.bootsel"))) buttonDown() {
  const uint32_t CS = 1;
  uint32_t irq = save_and_disable_interrupts();
  hw_write_masked(&ioqspi_hw->io[CS].ctrl, 2u << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB, IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
  for (volatile int i = 0; i < 1000; ++i) {}
  bool down = !(sio_hw->gpio_hi_in & (1u << CS));
  hw_write_masked(&ioqspi_hw->io[CS].ctrl, 0u << IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_LSB, IO_QSPI_GPIO_QSPI_SS_CTRL_OEOVER_BITS);
  restore_interrupts(irq);
  return down;
}

// ---------------------------------------------------------------- where the settings are kept
// One block of 4 KB, the fourth from the end of the flash. Login Key keeps its secret in the last three,
// so one Pico can be a Mute Key today and a Login Key tomorrow, and neither spoils what the other kept.
struct Store {
  static const uint32_t SECTOR = 4096, PAGE = 256;
  mbed::FlashIAP flash;
  uint32_t at = 0;
  bool fine = false;

  bool begin() {
    fine = flash.init() == 0;
    if (fine) {
      uint32_t end = flash.get_flash_start() + flash.get_flash_size();
      uint32_t unit = flash.get_page_size();                // the smallest piece that can be written
      fine = flash.get_sector_size(end - 1) == SECTOR && unit != 0 && PAGE % unit == 0;
      at = end - 4 * SECTOR;
    }
    return fine;
  }
  bool load(mutekey::Settings& s) {
    uint8_t b[mutekey::SAVED];
    return fine && flash.read(b, at, sizeof b) == 0 && mutekey::unpack(b, s);
  }
  bool save(const mutekey::Settings& s) {
    static uint8_t page[PAGE];
    memset(page, 0xFF, PAGE);
    mutekey::pack(s, page);
    return fine && flash.erase(at, SECTOR) == 0 && flash.program(page, at, PAGE) == 0;
  }
};

static Store store;
static mutekey::MuteKey key;
static bool ownSettings = false;       // false: the board started with the settings it comes with
static uint32_t flashAt = 0;
static bool flashed = false;

// ---------------------------------------------------------------- the light
static void light(uint32_t now) {
  if (flashed && (uint32_t)(now - flashAt) >= FLASH_MS) flashed = false;
  bool on = key.set.light == mutekey::REMEMBER ? (key.remembered && !key.holding) : (key.holding || flashed);
  digitalWrite(LIGHT_PIN, on ? HIGH : LOW);
}

// ---------------------------------------------------------------- the words over the serial port
static void answer(const char* line, bool tooLong) {
  static char reply[mutekey::REPLY_ROOM + 200];
  mutekey::Text t(reply, sizeof reply);
  bool changed = false;
  if (tooLong) t.add("error: That line is too long.\nready\n");
  else changed = mutekey::command(line, key.set, t, VERSION);

  if (changed) {
    key.apply();
    ownSettings = store.save(key.set);
    if (!ownSettings) Serial.print("error: The board could not keep that. It holds until the board is unplugged.\n");
  }
  if (!strncmp(reply, "Mute Key ", 9) && t.n >= 6) {      // status: add what only the board knows, before the last line
    t.n -= 6;
    reply[t.n] = 0;
    t.add("settings: ");
    t.add(ownSettings ? "your own" : "the ones it comes with");
    t.add("\nflash: ");
    t.add(store.fine ? "fine" : "FAILED. Settings cannot be kept");
    t.add("\npresses since it was plugged in: ");
    t.number(key.presses);
    t.add("\nthrown away because the computer did not listen: ");
    t.number(key.line.dropped);
    t.add("\nready\n");
  }
  Serial.print(reply);
}

static void console() {
  static char line[96];
  static size_t n = 0;
  static bool tooLong = false, lastWasCr = false;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' && lastWasCr) { lastWasCr = false; continue; }     // "\r\n" is one end of line, not two
    lastWasCr = c == '\r';
    if (c != '\r' && c != '\n') {
      if (n < sizeof(line) - 1) line[n++] = c;
      else tooLong = true;
      continue;
    }
    line[n] = 0;
    answer(line, tooLong);
    n = 0;
    tooLong = false;
  }
}

void setup() {
  pinMode(LIGHT_PIN, OUTPUT);
  Serial.begin(115200);
  key.set.defaults();
  ownSettings = store.begin() && store.load(key.set);
  key.button.longMs = LONG_PRESS_MS;
  key.button.gapMs = SECOND_PRESS_MS;
  key.apply();
}

void loop() {
  uint32_t now = millis();
  static uint32_t looked = 0;
  if ((uint32_t)(now - looked) >= BUTTON_EVERY_MS) {
    looked = now;
    key.tick(buttonDown(), now);
  }

  uint8_t bytes[mutekey::REPORT_MAX];
  bool isDown = false;
  uint8_t n = key.line.due(now, bytes, isDown);
  if (n) {
    HID_REPORT out;
    out.length = n;
    memcpy(out.data, bytes, n);
    if (hid.send_nb(&out)) {             // false: the computer is not ready. The same report comes round again
      key.line.sent(now);
      if (isDown) { flashed = true; flashAt = now; }
    }
  }
  light(now);
  console();
}
