// A Bluetooth remote with two buttons, louder and quieter, made with the BLE library that comes with the esp32 core.
// A phone sees it as an ordinary remote control. No driver and no app.
#pragma once
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>

#include "shot_logic.h"

namespace bleshutter {

class Link : public BLEServerCallbacks {
 public:
  // `name` is what shows in the Bluetooth list of the phone.
  void begin(const char *name) {
    BLEDevice::init(name);
    BLEServer *server = BLEDevice::createServer();
    server->setCallbacks(this);
    hid = new BLEHIDDevice(server);
    buttons = hid->inputReport(shot::REPORT_ID);
    hid->manufacturer()->setValue("Second Build");
    hid->pnp(0x01, 0xe502, 0x0100, 0x0001);          // maker of the radio: Espressif, as the Bluetooth list knows it
    hid->hidInfo(0x00, 0x01);
    BLESecurity security;                             // pairs once, with no number to type, and remembers the phone
    security.setAuthenticationMode(ESP_LE_AUTH_BOND);
    security.setCapability(ESP_IO_CAP_NONE);
    security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    hid->reportMap((uint8_t *)shot::REPORT_MAP, sizeof shot::REPORT_MAP);
    hid->startServices();
    BLEAdvertising *adv = server->getAdvertising();
    adv->setAppearance(0x03C0);                       // "a thing with buttons", not a keyboard
    adv->addServiceUUID(hid->hidService()->getUUID());
    adv->start();
    hid->setBatteryLevel(100);
  }
  bool connected() const { return linked; }

  // Holds one button down, or lets it go.
  void key(shot::Key which, bool down) {
    if (!linked) return;
    uint8_t r = shot::report(which, down);
    buttons->setValue(&r, 1);
    buttons->notify();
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
  // A phone that knows this remote from before does not always say again that it is listening.
  // Without this, the first press after a reconnect can go nowhere.
  void listen(bool on) {
    BLE2902 *d = buttons ? (BLE2902 *)buttons->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)) : nullptr;
    if (d) d->setNotifications(on);
  }
  BLEHIDDevice *hid = nullptr;
  BLECharacteristic *buttons = nullptr;
  volatile bool linked = false;
};

}  // namespace bleshutter
