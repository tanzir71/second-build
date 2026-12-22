// A Bluetooth keyboard, media keys and a mouse, made with the BLE library that comes with the esp32 core.
// A computer or phone sees it as an ordinary wireless keyboard. No driver and no app.
// The same file is in Slide Key, Type Key and Stay Awake.
#pragma once
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#include <HIDTypes.h>

namespace blekeys {

// Key numbers from the USB keyboard table. Letters and digits are worked out in keys_logic.h where a project needs them.
enum : uint8_t { KEY_B = 0x05, KEY_ENTER = 0x28, KEY_ESC = 0x29, KEY_TAB = 0x2B, KEY_SPACE = 0x2C, KEY_RIGHT = 0x4F, KEY_LEFT = 0x50, KEY_DOWN = 0x51, KEY_UP = 0x52, KEY_PAGE_UP = 0x4B, KEY_PAGE_DOWN = 0x4E };
enum : uint8_t { SHIFT = 0x02 };
// Media keys from the consumer table.
enum : uint16_t { MEDIA_PLAY = 0xCD, MEDIA_NEXT = 0xB5, MEDIA_BACK = 0xB6, MEDIA_MUTE = 0xE2, MEDIA_LOUDER = 0xE9, MEDIA_QUIETER = 0xEA };

// What this device tells the computer about itself: three kinds of report.
static const uint8_t REPORT_MAP[] = {
  USAGE_PAGE(1), 0x01, USAGE(1), 0x06, COLLECTION(1), 0x01, REPORT_ID(1), 0x01,                 // 1: keyboard
  USAGE_PAGE(1), 0x07, USAGE_MINIMUM(1), 0xE0, USAGE_MAXIMUM(1), 0xE7, LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(1), 0x01,
  REPORT_SIZE(1), 0x01, REPORT_COUNT(1), 0x08, HIDINPUT(1), 0x02,                               //    shift, ctrl and the like
  REPORT_COUNT(1), 0x01, REPORT_SIZE(1), 0x08, HIDINPUT(1), 0x01,                               //    one byte that is not used
  REPORT_COUNT(1), 0x05, REPORT_SIZE(1), 0x01, USAGE_PAGE(1), 0x08, USAGE_MINIMUM(1), 0x01, USAGE_MAXIMUM(1), 0x05, HIDOUTPUT(1), 0x02,
  REPORT_COUNT(1), 0x01, REPORT_SIZE(1), 0x03, HIDOUTPUT(1), 0x01,                              //    the computer's lights, ignored
  REPORT_COUNT(1), 0x06, REPORT_SIZE(1), 0x08, LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(1), 0x65,
  USAGE_PAGE(1), 0x07, USAGE_MINIMUM(1), 0x00, USAGE_MAXIMUM(1), 0x65, HIDINPUT(1), 0x00,       //    up to six keys at once
  END_COLLECTION(0),
  USAGE_PAGE(1), 0x0C, USAGE(1), 0x01, COLLECTION(1), 0x01, REPORT_ID(1), 0x02,                 // 2: media keys
  LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(2), 0xFF, 0x03, USAGE_MINIMUM(1), 0x00, USAGE_MAXIMUM(2), 0xFF, 0x03,
  REPORT_SIZE(1), 0x10, REPORT_COUNT(1), 0x01, HIDINPUT(1), 0x00,
  END_COLLECTION(0),
  USAGE_PAGE(1), 0x01, USAGE(1), 0x02, COLLECTION(1), 0x01, USAGE(1), 0x01, COLLECTION(1), 0x00, REPORT_ID(1), 0x03,   // 3: mouse
  USAGE_PAGE(1), 0x09, USAGE_MINIMUM(1), 0x01, USAGE_MAXIMUM(1), 0x03, LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(1), 0x01,
  REPORT_COUNT(1), 0x03, REPORT_SIZE(1), 0x01, HIDINPUT(1), 0x02, REPORT_COUNT(1), 0x01, REPORT_SIZE(1), 0x05, HIDINPUT(1), 0x01,
  USAGE_PAGE(1), 0x01, USAGE(1), 0x30, USAGE(1), 0x31, USAGE(1), 0x38, LOGICAL_MINIMUM(1), 0x81, LOGICAL_MAXIMUM(1), 0x7F,
  REPORT_SIZE(1), 0x08, REPORT_COUNT(1), 0x03, HIDINPUT(1), 0x06,
  END_COLLECTION(0), END_COLLECTION(0),
};

class Link : public BLEServerCallbacks {
 public:
  // `name` is what shows in the Bluetooth list of the computer. `mouse` only changes the picture next to it.
  void begin(const char *name, bool mouse = false) {
    BLEDevice::init(name);
    BLEServer *server = BLEDevice::createServer();
    server->setCallbacks(this);
    hid = new BLEHIDDevice(server);
    keyboard = hid->inputReport(1);
    hid->outputReport(1);
    consumer = hid->inputReport(2);
    pointer = hid->inputReport(3);
    hid->manufacturer()->setValue("Second Build");
    hid->pnp(0x01, 0xe502, 0x0100, 0x0001);          // maker of the radio: Espressif, as the Bluetooth list knows it
    hid->hidInfo(0x00, 0x01);
    BLESecurity security;                             // pairs once, with no number to type, and remembers the computer
    security.setAuthenticationMode(ESP_LE_AUTH_BOND);
    security.setCapability(ESP_IO_CAP_NONE);
    security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    hid->reportMap((uint8_t *)REPORT_MAP, sizeof REPORT_MAP);
    hid->startServices();
    BLEAdvertising *adv = server->getAdvertising();
    adv->setAppearance(mouse ? HID_MOUSE : HID_KEYBOARD);
    adv->addServiceUUID(hid->hidService()->getUUID());
    adv->start();
    hid->setBatteryLevel(100);
  }
  bool connected() const { return linked; }

  // Presses one key and lets it go again.
  void tap(uint8_t key, uint8_t modifiers = 0) {
    uint8_t r[8] = {modifiers, 0, key, 0, 0, 0, 0, 0};
    send(keyboard, r, sizeof r);
    memset(r, 0, sizeof r);
    send(keyboard, r, sizeof r);
  }
  void media(uint16_t key) {
    uint8_t r[2] = {(uint8_t)key, (uint8_t)(key >> 8)};
    send(consumer, r, sizeof r);
    r[0] = r[1] = 0;
    send(consumer, r, sizeof r);
  }
  // Moves the pointer. One step is one dot on the screen.
  void move(int8_t dx, int8_t dy) {
    uint8_t r[4] = {0, (uint8_t)dx, (uint8_t)dy, 0};
    send(pointer, r, sizeof r);
  }

 private:
  void onConnect(BLEServer *) override {
    listen(true);
    linked = true;
  }
  void onDisconnect(BLEServer *server) override {
    linked = false;
    listen(false);
    server->getAdvertising()->start();               // be findable again
  }
  // A computer that knows this keyboard from before does not always say again that it is listening.
  // Without this, the first press after a reconnect can go nowhere.
  void listen(bool on) {
    for (BLECharacteristic *c : {keyboard, consumer, pointer}) {
      BLE2902 *d = c ? (BLE2902 *)c->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)) : nullptr;
      if (d) d->setNotifications(on);
    }
  }
  void send(BLECharacteristic *to, uint8_t *report, size_t length) {
    if (!linked) return;
    to->setValue(report, length);
    to->notify();
    delay(12);                                        // slower than this and nothing is lost on the way
  }
  BLEHIDDevice *hid = nullptr;
  BLECharacteristic *keyboard = nullptr, *consumer = nullptr, *pointer = nullptr;
  volatile bool linked = false;
};

}  // namespace blekeys
