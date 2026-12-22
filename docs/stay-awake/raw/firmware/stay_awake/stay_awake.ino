// Stay Awake: an ESP32 that keeps a computer from going to sleep while a long job runs.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// The computer sees a Bluetooth mouse. Every 50 seconds the pointer moves one dot to the right and
// one dot back, which you cannot see. The BOOT button switches it on and off. The light is on while it works.
#include <esp_timer.h>

#include "ble_keys.h"
#include "config.h"
#include "awake_logic.h"
#include "press_logic.h"

blekeys::Link mouse;
press::Button button;
awake::Plan plan;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  plan.everyS = NUDGE_EVERY;
  plan.stopAfterS = (uint32_t)(STOP_AFTER_HOURS) * 3600;
  if (START_ON) plan.start(upSeconds());
  mouse.begin(BLUETOOTH_NAME, true);
  Serial.printf("\nStay Awake. On your computer, add the Bluetooth device \"%s\".\nPress BOOT to switch it %s.\n", BLUETOOTH_NAME, plan.on ? "off" : "on");
}

void loop() {
  const uint32_t now = millis(), up = upSeconds();
  if (button.tick(digitalRead(BOOT_BUTTON) == LOW, now)) {
    plan.toggle(up);
    Serial.println(plan.on ? "On." : "Off.");
  }
  const bool was = plan.on;
  if (mouse.connected() && plan.tick(up)) {
    mouse.move(1, 0);
    mouse.move(-1, 0);
  }
  if (was && !plan.on) Serial.println("Off by itself: the hours in config.h are over. Press BOOT to start again.");

  // The light: on while it works, a slow blink while it is on but no computer is connected, off when it is off.
  digitalWrite(PIN_LED, plan.on && (mouse.connected() || (now / 700) % 2));
  delay(4);
}
