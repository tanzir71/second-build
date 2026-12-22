// Type Key: an ESP32 that types a text you saved, when you press its button.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// The computer sees a Bluetooth keyboard. Press BOOT once for text 1, twice for text 2, up to four.
// The texts are set over the USB cable and stay in the board. Do not keep passwords in it: see the guide.
#include <Preferences.h>

#include "ble_keys.h"
#include "config.h"
#include "keys_logic.h"
#include "press_logic.h"

blekeys::Link keyboard;
press::Button button;
Preferences prefs;
char text[keys::SLOTS][keys::MAX_TEXT + 1];

const char *slotName(int i) {
  static const char *names[keys::SLOTS] = {"t1", "t2", "t3", "t4"};
  return names[i];
}

void typeOut(int i) {
  if (!text[i][0]) { Serial.printf("Text %d is empty.\n", i + 1); return; }
  if (!keyboard.connected()) { Serial.println("Not typed: no computer is connected."); return; }
  digitalWrite(PIN_LED, HIGH);
  for (const char *p = text[i]; *p; p++) {
    uint8_t key; bool shift;
    if (keys::keyFor(*p, key, shift)) keyboard.tap(key, shift ? blekeys::SHIFT : 0);
  }
  digitalWrite(PIN_LED, LOW);
  Serial.printf("Typed text %d.\n", i + 1);
}

// The number in "set 2 hello", "type 2" or "clear 2", as 0 to 3. -1 when there is none at that place.
int slotAt(const String &c, unsigned place) {
  const int i = c.length() > place ? c.charAt(place) - '1' : -1;
  return i >= 0 && i < keys::SLOTS ? i : -1;
}

void usbCommand(String c) {
  c.trim();
  if (c == "list") {
    for (int i = 0; i < keys::SLOTS; i++) {
      char line[keys::MAX_TEXT * 2 + 1];
      keys::show(text[i], line);
      Serial.printf("%d press%s: %s\n", i + 1, i ? "es" : "", text[i][0] ? line : "(empty)");
    }
    Serial.println(keyboard.connected() ? "A computer is connected." : "No computer is connected.");
  } else if (c.startsWith("set ") && slotAt(c, 4) >= 0 && c.charAt(5) == ' ') {
    const int i = slotAt(c, 4);
    char kept[keys::MAX_TEXT + 1];
    if (keys::prepare(c.c_str() + 6, kept) <= 0) {
      Serial.printf("Not saved. A text has 1 to %d letters, and only those on a US keyboard. Write \\n for Enter and \\t for Tab.\n", keys::MAX_TEXT);
      return;
    }
    strcpy(text[i], kept);
    prefs.putString(slotName(i), kept);
    Serial.printf("Saved as text %d.\n", i + 1);
  } else if (c.startsWith("clear ") && c.length() == 7 && slotAt(c, 6) >= 0) {
    const int i = slotAt(c, 6);
    text[i][0] = 0;
    prefs.remove(slotName(i));
    Serial.printf("Text %d is empty now.\n", i + 1);
  } else if (c.startsWith("type ") && c.length() == 6 && slotAt(c, 5) >= 0) {
    Serial.println("Typing in three seconds. Click where the text should go.");
    delay(3000);
    typeOut(slotAt(c, 5));
  } else if (c.length()) {
    Serial.println("list | set 1 your text | clear 1 | type 1");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  prefs.begin("typekey", false);
  for (int i = 0; i < keys::SLOTS; i++) {             // a kept text is used only if every letter of it can still be typed
    const String kept = prefs.getString(slotName(i), "");
    bool ok = kept.length() <= keys::MAX_TEXT;
    for (size_t k = 0; ok && k < kept.length(); k++) { uint8_t key; bool shift; ok = keys::keyFor(kept[k], key, shift); }
    strcpy(text[i], ok ? kept.c_str() : "");
  }
  button.gapMs = PRESS_GAP;
  keyboard.begin(BLUETOOTH_NAME);
  Serial.printf("\nType Key. On your computer, add the Bluetooth device \"%s\".\nSend \"list\" to see the texts.\n", BLUETOOTH_NAME);
}

void loop() {
  const uint32_t now = millis();
  const int what = button.tick(digitalRead(BOOT_BUTTON) == LOW, now);
  if (what >= 1 && what <= keys::SLOTS) typeOut(what - 1);
  else if (what > keys::SLOTS) Serial.printf("%d presses: there are only %d texts.\n", what, keys::SLOTS);
  digitalWrite(PIN_LED, !keyboard.connected() && (now / 700) % 2);      // slow blink: waiting for a computer
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(4);
}
