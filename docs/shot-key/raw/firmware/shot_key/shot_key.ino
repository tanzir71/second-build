// Shot Key: an ESP32 that is a wireless camera button for your phone.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// The phone sees a Bluetooth remote with a "louder" button. A camera app takes a photo when it gets that button.
// The BOOT button on the board is the trigger:
//   a short press      one photo, now
//   a long press       wait ten seconds, then three photos
//   a very long press  one photo every five seconds, until the next press
#include "ble_shutter.h"
#include "config.h"
#include "press_logic.h"
#include "shot_logic.h"

bleshutter::Link phone;
press::Button button;
shot::Remote remote;

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  button.longMs = LONG_PRESS;
  button.veryLongMs = VERY_LONG_PRESS;
  remote.plan.waitS = WAIT_SECONDS;
  remote.plan.shots = PHOTOS_AFTER_THE_WAIT;
  remote.plan.gapS = SECONDS_BETWEEN_THEM;
  remote.plan.everyS = SECONDS_BETWEEN_PHOTOS;
  remote.plan.stopAfter = STOP_AFTER_PHOTOS;
  remote.plan.tapMs = KEY_HELD_FOR;
  remote.plan.fix();
  phone.begin(BLUETOOTH_NAME);
  Serial.printf("\nShot Key. On your phone, add the Bluetooth device \"%s\".\n", BLUETOOTH_NAME);
}

void loop() {
  const uint32_t now = millis();
  const int what = button.tick(digitalRead(BOOT_BUTTON) == LOW, now);
  const shot::Press press = what >= 1 ? shot::SHORT : what == press::LONG_HOLD ? shot::LONG : what == press::VERY_LONG_HOLD ? shot::VERY_LONG : shot::NO_PRESS;
  const bool linked = phone.connected();
  const shot::Mode before = remote.mode;

  const shot::Send send = remote.tick(press, linked, now);
  if (send == shot::KEY_DOWN) phone.key(SHUTTER_KEY, true);
  if (send == shot::KEY_UP) phone.key(SHUTTER_KEY, false);

  // What it does, in words, for whoever watches over USB.
  if (press != shot::NO_PRESS && !linked) Serial.println("Not sent: no phone is connected.");
  if (send == shot::KEY_DOWN) Serial.printf("photo %lu\n", (unsigned long)remote.total);
  if (remote.mode != before) {
    if (remote.mode == shot::WAITING) Serial.printf("In %d seconds: %d photos.\n", remote.plan.waitS, remote.plan.shots);
    if (remote.mode == shot::EVERY) Serial.printf("One photo every %d seconds. Press to stop.\n", remote.plan.everyS);
    if (remote.mode == shot::IDLE) Serial.println("Done.");
  }

  digitalWrite(PIN_LED, remote.light(linked, button.holding(now), now));
  delay(4);
}
