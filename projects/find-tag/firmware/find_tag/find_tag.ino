// Find Tag: an ESP32 that Apple's Find My network can locate, for your own bag, bike or car.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// It sends one short Bluetooth message every two seconds, in the format the OpenHaystack project
// worked out. iPhones that pass by report where they heard it, encrypted so that only the holder
// of the private key can read it. The board holds the public key only. The key never changes, so
// phones and apps that look for unwanted trackers can see this tag. Use it on your own things only.
#include <Preferences.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <esp_timer.h>

#include "config.h"
#include "find_logic.h"

Preferences prefs;
uint8_t key[findtag::KEY_BYTES];
bool haveKey = false, radioOn = false, sending = false;
volatile bool dataSet = false;
uint32_t startedAt = 0;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

static esp_ble_adv_params_t advParams = {
    .adv_int_min = (uint16_t)(SEND_EVERY_MS * 8 / 5),      // in steps of 0.625 ms
    .adv_int_max = (uint16_t)(SEND_EVERY_MS * 8 / 5),
    .adv_type = ADV_TYPE_NONCONN_IND,                      // nobody can connect to it
    .own_addr_type = BLE_ADDR_TYPE_RANDOM,
    .peer_addr = {0},
    .peer_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

void gapEvent(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
  if (event == ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT) {
    dataSet = true;
    esp_ble_gap_start_advertising(&advParams);
  } else if (event == ESP_GAP_BLE_ADV_START_COMPLETE_EVT) {
    sending = param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS;
  } else if (event == ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT) {
    sending = false;
  }
}

bool startRadio() {
  if (radioOn) return true;
  if (!btStart()) return false;
  if (esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) return false;
  if (esp_ble_gap_register_callback(gapEvent) != ESP_OK) return false;
  radioOn = true;
  return true;
}

// Starts sending with the key in hand, or stops when there is none.
void applyKey() {
  if (!startRadio()) {
    Serial.println("Bluetooth did not start. Unplug the board, plug it in again, and send status.");
    return;
  }
  if (sending) {
    esp_ble_gap_stop_advertising();
    for (int i = 0; i < 50 && sending; i++) delay(10);
  }
  if (!haveKey) return;
  uint8_t addr[6], adv[findtag::ADVERT_BYTES];
  findtag::address(key, addr);
  findtag::advert(key, 0, adv);
  dataSet = false;
  if (esp_ble_gap_set_rand_addr(addr) != ESP_OK || esp_ble_gap_config_adv_data_raw(adv, sizeof adv) != ESP_OK)
    Serial.println("The board refused the key. Send status, and tell us in an issue what it shows.");
  startedAt = upSeconds();
}

void usbCommand(String c) {
  c.trim();
  if (c == "status") {
    if (!haveKey) {
      Serial.println("No key yet. Make one on a computer with tools/keys.mjs, then send: key and the advertisement key.");
    } else {
      uint8_t addr[6];
      char text[findtag::KEY_BYTES * 2 + 1], a[13];
      findtag::address(key, addr);
      findtag::hexOf(key, findtag::KEY_BYTES, text);
      findtag::hexOf(addr, 6, a);
      Serial.printf("key: %s\nBluetooth address: %.2s:%.2s:%.2s:%.2s:%.2s:%.2s\n", text, a, a + 2, a + 4, a + 6, a + 8, a + 10);
      Serial.printf("now: %s\n", sending ? "sending, once every two seconds" : "NOT sending");
      if (sending) Serial.printf("sending for: %lu minutes\n", (unsigned long)((upSeconds() - startedAt) / 60));
    }
  } else if (c.startsWith("key ")) {
    uint8_t fresh[findtag::KEY_BYTES];
    if (!findtag::readKey(c.c_str() + 4, fresh)) {
      Serial.println("Not saved. Give the advertisement key: 56 hex digits, or the 40 letters that end in ==.");
      Serial.println("Give the advertisement key only. The private key stays on your computer.");
      return;
    }
    memcpy(key, fresh, sizeof key);
    prefs.putBytes("key", key, sizeof key);
    haveKey = true;
    applyKey();
    Serial.println("Saved. The tag is sending. It keeps the key when the power goes.");
  } else if (c == "clear") {
    prefs.remove("key");
    haveKey = false;
    memset(key, 0, sizeof key);
    applyKey();
    Serial.println("The key is removed. The tag is silent.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | key advertisement-key | clear | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("findtag", false);
  haveKey = prefs.getBytesLength("key") == sizeof key && prefs.getBytes("key", key, sizeof key) == sizeof key;
  esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);       // only the low-energy half is used
  applyKey();
  Serial.println("\nFind Tag. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 200) typed += c;
  }
  const uint32_t now = millis();
  bool light;
  if (!haveKey) light = (now / 150) % 2;                          // fast: it has no key
  else if (!sending) light = (now / 500) % 2;                     // slow: it has a key and is not sending
  else light = SHOW_LIGHT && now % 10000 < 30;                    // one short wink every ten seconds
  digitalWrite(PIN_LED, light ? HIGH : LOW);
  delay(10);
}
