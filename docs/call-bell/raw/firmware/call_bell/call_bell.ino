// Call Bell: two ESP32 boards. Press the button on one, the other one rings.
// No Wi-Fi network, no router, no internet: the boards talk to each other directly (ESP-NOW).
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
// Put this same program on both boards. The rules are in bell_logic.h.
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include "bell_logic.h"
#include "config.h"

#define CORE3 (ESP_ARDUINO_VERSION_MAJOR >= 3)   // the esp32 core changed a few names in version 3

static const uint8_t EVERYONE[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

struct Mail { uint8_t data[sizeof(bell::Packet)]; uint8_t len; };
QueueHandle_t inbox;      // radio messages wait here until loop() has time for them
bell::Bell *door = nullptr;
uint32_t myId = 0;

// Version 3 of the esp32 core tells us more about the sender. We do not need it.
#if CORE3
typedef const esp_now_recv_info_t *Sender;
#else
typedef const uint8_t *Sender;
#endif

// This runs inside the radio's own task, so it only puts the message in the queue.
void onRadio(Sender, const uint8_t *data, int len) {
  Mail m;
  if (len != (int)sizeof m.data) return;
  memcpy(m.data, data, sizeof m.data);
  m.len = (uint8_t)len;
  xQueueSend(inbox, &m, 0);
}

bool startRadio() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(RADIO_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onRadio);
  esp_now_peer_info_t all = {};
  memcpy(all.peer_addr, EVERYONE, 6);
  all.channel = 0;          // the channel the radio is on
  all.encrypt = false;
  return esp_now_add_peer(&all) == ESP_OK;
}

void usbCommand(String c) {
  c.trim();
  if (c == "status") {
    Serial.printf("house number %d, radio channel %d, this board %08lx\nthe other side: %s\n", HOUSE_NUMBER, RADIO_CHANNEL, (unsigned long)myId,
                  !door->heardYet() ? "not heard since this board started" : door->quiet(millis()) ? "SILENT for more than 35 seconds" : "heard in the last 35 seconds");
  } else if (c == "ring") {
    door->press(millis());
    Serial.println("Ringing the other side.");
  } else if (c == "beep") {   // to find out which way your buzzer module works
    digitalWrite(PIN_BUZZER, BUZZER_ON);
    delay(300);
    digitalWrite(PIN_BUZZER, !BUZZER_ON);
    Serial.println("Beeped once.");
  } else if (c.length()) {
    Serial.println("status | ring | beep");
  }
}

void setup() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, !BUZZER_ON);
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  pinMode(PIN_PUSH, INPUT_PULLUP);
  Serial.begin(115200);

  inbox = xQueueCreate(8, sizeof(Mail));
  const uint64_t mac = ESP.getEfuseMac();
  myId = (uint32_t)(mac >> 16) ^ (uint32_t)mac;   // different on every board
  door = new bell::Bell(HOUSE_NUMBER, myId, (uint16_t)esp_random());
  const bool ok = startRadio();
  digitalWrite(PIN_BUZZER, BUZZER_ON);   // one short beep, so you hear that the buzzer is wired the right way
  delay(120);
  digitalWrite(PIN_BUZZER, !BUZZER_ON);
  Serial.printf("\nCall Bell, house number %d, this board %08lx.\n%s\n", HOUSE_NUMBER, (unsigned long)myId,
                ok ? "Press BOOT to ring the other side. Send \"status\" to see more." : "The radio did not start. Unplug the board and plug it in again.");
}

void loop() {
  const uint32_t ms = millis();

  // either button, held for 30 ms so that a bouncing contact is one press
  static uint32_t downSince = 0;
  static bool handled = false;
  if (digitalRead(BOOT_BUTTON) == LOW || digitalRead(PIN_PUSH) == LOW) {
    if (!downSince) downSince = ms | 1;
    if (!handled && ms - downSince > 30) {
      handled = true;
      door->press(ms);
    }
  } else {
    downSince = 0;
    handled = false;
  }

  Mail m;
  while (xQueueReceive(inbox, &m, 0) == pdTRUE) door->receive(m.data, m.len, ms);
  door->tick(ms);
  bell::Packet p;
  while (door->takePacket(p)) esp_now_send(EVERYONE, (const uint8_t *)&p, sizeof p);

  digitalWrite(PIN_BUZZER, door->buzzer(ms) ? BUZZER_ON : !BUZZER_ON);
  digitalWrite(PIN_LED, door->light(ms));
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
