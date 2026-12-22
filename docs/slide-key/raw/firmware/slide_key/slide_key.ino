// Slide Key: an ESP32 that is a wireless clicker for your slides.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// The computer sees a Bluetooth keyboard. The BOOT button on the board presses its keys:
// a short press is the next slide, a long press is one slide back, a very long press makes the screen black.
#include "ble_keys.h"
#include "config.h"
#include "press_logic.h"

blekeys::Link keys;
press::Button button;
uint32_t flashUntil = 0;

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  button.longMs = LONG_PRESS;
  button.veryLongMs = VERY_LONG_PRESS;
  keys.begin(BLUETOOTH_NAME);
  Serial.printf("\nSlide Key. On your computer, add the Bluetooth device \"%s\".\n", BLUETOOTH_NAME);
}

void loop() {
  const uint32_t now = millis();
  const int what = button.tick(digitalRead(BOOT_BUTTON) == LOW, now);
  if (what && keys.connected()) {
    keys.tap(what == 1 ? KEY_FOR_NEXT : what == press::LONG_HOLD ? KEY_FOR_BACK : KEY_FOR_BLACK);
    Serial.println(what == 1 ? "next" : what == press::LONG_HOLD ? "back" : "black");
    flashUntil = now + 80;
  } else if (what) {
    Serial.println("Not sent: no computer is connected.");
  }

  // The light: slow blink while it waits for a computer, off when connected.
  // While you hold the button it comes on when the press is long enough for "back", and blinks fast for "black".
  const int hold = button.holding(now);
  bool light = keys.connected() ? false : (now / 700) % 2;
  if (hold == 1) light = true;
  if (hold == 2) light = (now / 80) % 2;
  if ((int32_t)(flashUntil - now) > 0) light = true;
  digitalWrite(PIN_LED, light);
  delay(4);
}
