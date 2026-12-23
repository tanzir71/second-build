// Login Key: a Raspberry Pi Pico as a security key for logging in to websites.
// It speaks FIDO U2F, the older and simpler kind of security key. A website asks for it after your password.
// You press the small white button on the board to say "yes, it is me".
//
// Arduino IDE: Boards Manager > "Arduino Mbed OS RP2040 Boards", then board "Raspberry Pi Pico".
// Or put login_key.uf2 on the board with no Arduino at all. The guide says how.
#include <Arduino.h>
#include "PluggableUSBHID.h"
#include "usb_phy_api.h"
#include "FlashIAP.h"
#include "mbedtls/bignum.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/ecp.h"
#include "mbedtls/entropy.h"
#include "hardware/address_mapped.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"
#include "hardware/sync.h"
#include "config.h"
#include "key_logic.h"

#define VERSION "0.1"

// ---------------------------------------------------------------- USB: what browsers look for
static const uint8_t FIDO_REPORT[] = {
    0x06, 0xD0, 0xF1,  // the page of uses that belongs to the FIDO Alliance
    0x09, 0x01,        // a security key
    0xA1, 0x01,
    0x09, 0x20, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x40, 0x81, 0x02,  // 64 bytes to the computer
    0x09, 0x21, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x40, 0x91, 0x02,  // 64 bytes from the computer
    0xC0};

class FidoHid : public arduino::USBHID {
 public:
  FidoHid() : arduino::USBHID(get_usb_phy(), key::REPORT, key::REPORT, 0x2e8a, 0x00c0, 1) {}

 protected:
  const uint8_t* report_desc() override {
    reportLength = sizeof(FIDO_REPORT);
    return FIDO_REPORT;
  }
};

static FidoHid hid;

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

// ---------------------------------------------------------------- what the rules need from the board
struct Board {
  mbed::FlashIAP flash;
  uint32_t base = 0;                   // where the key's three blocks start: the end of the flash
  bool flashFine = false, randomFine = false;
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context drbg;
  mbedtls_ecp_group curve;

  bool begin() {
    flashFine = flash.init() == 0;
    if (flashFine) {
      uint32_t end = flash.get_flash_start() + flash.get_flash_size();
      flashFine = flash.get_sector_size(end - 1) == key::SECTOR && flash.get_page_size() == key::PAGE;
      base = end - 3 * key::SECTOR;
    }
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_ecp_group_init(&curve);
    randomFine = mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, (const unsigned char*)"login-key", 9) == 0 &&
                 mbedtls_ecp_group_load(&curve, MBEDTLS_ECP_DP_SECP256R1) == 0;
    return flashFine && randomFine;
  }

  bool publicKey(const uint8_t priv[32], uint8_t pub[65]) {
    mbedtls_mpi d;
    mbedtls_ecp_point q;
    size_t n = 0;
    mbedtls_mpi_init(&d);
    mbedtls_ecp_point_init(&q);
    bool ok = mbedtls_mpi_read_binary(&d, priv, 32) == 0 && mbedtls_ecp_check_privkey(&curve, &d) == 0 &&
              mbedtls_ecp_mul(&curve, &q, &d, &curve.G, mbedtls_ctr_drbg_random, &drbg) == 0 &&
              mbedtls_ecp_point_write_binary(&curve, &q, MBEDTLS_ECP_PF_UNCOMPRESSED, &n, pub, 65) == 0 && n == 65;
    mbedtls_mpi_free(&d);              // this also overwrites the number
    mbedtls_ecp_point_free(&q);
    return ok;
  }

  // Signs the way RFC 6979 says: the same input always gives the same signature, so a weak random number cannot leak the key.
  bool sign(const uint8_t priv[32], const uint8_t hash[32], uint8_t r[32], uint8_t s[32]) {
    mbedtls_mpi d, R, S;
    mbedtls_mpi_init(&d);
    mbedtls_mpi_init(&R);
    mbedtls_mpi_init(&S);
    bool ok = mbedtls_mpi_read_binary(&d, priv, 32) == 0 &&
              mbedtls_ecdsa_sign_det_ext(&curve, &R, &S, &d, hash, 32, MBEDTLS_MD_SHA256, mbedtls_ctr_drbg_random, &drbg) == 0 &&
              mbedtls_mpi_write_binary(&R, r, 32) == 0 && mbedtls_mpi_write_binary(&S, s, 32) == 0;
    mbedtls_mpi_free(&d);
    mbedtls_mpi_free(&R);
    mbedtls_mpi_free(&S);
    return ok;
  }

  void random(uint8_t* to, size_t n) {
    if (mbedtls_ctr_drbg_random(&drbg, to, n) != 0) {
      memset(to, 0, n);
      randomFine = false;              // the key stops working, in loop()
    }
  }

  void flashRead(uint32_t at, uint8_t* to, size_t n) {
    if (!flashFine || flash.read(to, base + at, n) != 0) memset(to, 0, n);   // zeros never pass for a good block
  }
  void flashErase(uint32_t block) {
    if (flashFine) flash.erase(base + block * key::SECTOR, key::SECTOR);
  }
  void flashWrite(uint32_t at, const uint8_t* page) {
    if (flashFine) flash.program(page, base + at, key::PAGE);
  }

  void send(const uint8_t* report) {
    HID_REPORT out;
    out.length = key::REPORT;
    memcpy(out.data, report, key::REPORT);
    hid.send(&out);
  }
};

static Board board;
static key::Key<Board> fido(board);
static bool selfTestFine = false;

// The board works out an answer that is known from a book. If its arithmetic were wrong, the key would refuse to work.
static bool selfTest() {
  uint8_t pub[65], digest[32], r[32], s[32];
  key::sha256((const uint8_t*)key::known::MESSAGE, strlen(key::known::MESSAGE), digest);
  return board.publicKey(key::known::PRIVATE, pub) && memcmp(pub, key::known::PUBLIC, 65) == 0 &&
         board.sign(key::known::PRIVATE, digest, r, s) && memcmp(r, key::known::R, 32) == 0 && memcmp(s, key::known::S, 32) == 0;
}

// ---------------------------------------------------------------- the light, and the words over the serial port
static void light(uint32_t now) {
  bool on = false;
  if (fido.broken) on = (now / 60) % 2;                       // a fast flicker: something is wrong, type status
  else if (fido.winking(now)) on = (now / 80) % 2;
  else if (fido.asking(now)) on = (now / BLINK_MS) % 2;       // a website waits for your press
  digitalWrite(LIGHT_PIN, on ? HIGH : LOW);
}

static void status() {
  Serial.println("Login Key " VERSION);
  Serial.print("Arithmetic test at start: ");
  Serial.println(selfTestFine ? "passed" : "FAILED. The key will not work");
  Serial.print("Flash: ");
  Serial.println(board.flashFine ? "fine" : "FAILED. The key will not work");
  Serial.print("Random numbers: ");
  Serial.println(board.randomFine ? "fine" : "FAILED. The key will not work");
  if (fido.fresh) Serial.println("This start made a new secret: the key is new, or it was wiped.");
  Serial.print("Since it was plugged in: registered ");
  Serial.print(fido.registered);
  Serial.print(" times, logged in ");
  Serial.print(fido.logins);
  Serial.print(" times, said no ");
  Serial.print(fido.refused);
  Serial.println(" times.");
  Serial.print("Logins counted in all: ");
  Serial.println(fido.counter());
  Serial.println("Type wipe to erase the key.");
}

static void console(uint32_t now) {
  static char line[16];
  static size_t n = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (n < sizeof(line) - 1) line[n++] = c; continue; }
    line[n] = 0;
    n = 0;
    if (!strcmp(line, "status")) status();
    else if (!strcmp(line, "wipe")) {
      fido.armWipe(now);
      Serial.println("Press the white button on the board within 10 seconds to erase the key.");
      Serial.println("Every website you registered it with will stop knowing it. Do nothing to keep it.");
    } else if (line[0]) Serial.println("Commands: status, wipe");
  }
}

void setup() {
  pinMode(LIGHT_PIN, OUTPUT);
  Serial.begin(115200);
  selfTestFine = board.begin() && selfTest();
  if (selfTestFine) fido.begin();      // without this the key stays "broken" and answers every request with an error
}

void loop() {
  uint32_t now = millis();
  static uint32_t looked = 0;
  static bool down = false;
  if (now - looked >= BUTTON_EVERY_MS) { looked = now; down = buttonDown(); }
  fido.tick(now, down);
  if (!board.randomFine || !board.flashFine) fido.broken = true;
  if (fido.wiped) {
    fido.wiped = false;
    if (Serial) Serial.println("Erased. The key is a new key now.");
  }

  HID_REPORT in;
  if (hid.read_nb(&in)) {
    uint8_t report[key::REPORT] = {0};
    memcpy(report, in.data, in.length < (uint32_t)key::REPORT ? in.length : key::REPORT);
    fido.packet(report, millis());
  }
  light(now);
  console(now);
}
