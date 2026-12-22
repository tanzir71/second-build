// Tag Scan: an ESP32 that lists the Bluetooth trackers near you, and flags one that stays with you.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module",
// and set Tools > Partition Scheme to "Huge APP". No other library.
//
// It only listens. It never connects to a tracker and never sends anything to one.
// It makes its own small Wi-Fi so that a phone can read the list.
#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "tag_logic.h"
#include "page.h"

struct Heard { uint8_t mac[6]; uint8_t kind; int8_t rssi; };
QueueHandle_t heardQueue;              // from the Bluetooth task to loop()
WebServer server(80);
tags::Table table;
volatile uint32_t messages = 0;        // every Bluetooth message, tracker or not: shows that the radio works
volatile bool listening = false;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

class Listener : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    messages++;
    const tags::Kind kind = tags::classify(device.getPayload(), device.getPayloadLength());
    if (kind == tags::NONE) return;
    Heard h;
    memcpy(h.mac, device.getAddress().getNative(), 6);
    h.kind = kind;
    h.rssi = (int8_t)device.getRSSI();
    xQueueSend(heardQueue, &h, 0);     // if the queue is full this one is dropped. The tracker repeats itself every two seconds
  }
};

void listenDone(BLEScanResults) { listening = false; }

void listen() {
  BLEScan *scan = BLEDevice::getScan();
  scan->clearResults();
  listening = scan->start(10, listenDone, false);      // ten seconds, then loop() starts it again
}

const char *kindName(uint8_t k) {
  static const char *names[tags::KINDS] = {"", "AirTag", "Apple Find My", "Tile", "Samsung SmartTag", "Google Find My Device", "Chipolo", "Pebblebee"};
  return k < tags::KINDS ? names[k] : "";
}

String stateJson() {
  const uint32_t now = upSeconds();
  String s;
  s.reserve(160 + table.count * 96);
  s += "{\"up\":";
  s += now;
  s += ",\"messages\":";
  s += (uint32_t)messages;
  s += ",\"flagAfter\":";
  s += table.flagAfterMin;
  s += ",\"tags\":[";
  for (int i = 0; i < table.count; i++) {
    const tags::Tag &t = table.tag[i];
    char id[9];
    snprintf(id, sizeof id, "%02x:%02x:%02x", t.mac[3], t.mac[4], t.mac[5]);
    if (i) s += ',';
    s += "{\"id\":\"";
    s += id;
    s += "\",\"kind\":";
    s += t.kind;
    s += ",\"rssi\":";
    s += t.rssi;
    s += ",\"best\":";
    s += t.best;
    s += ",\"min\":";
    s += t.minutes;
    s += ",\"first\":";
    s += now - t.first;
    s += ",\"last\":";
    s += now - t.last;
    s += '}';
  }
  s += "]}";
  return s;
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  table.flagAfterMin = FLAG_AFTER_MINUTES;
  heardQueue = xQueueCreate(24, sizeof(Heard));

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_NAME, strlen(AP_PASSWORD) >= 8 ? AP_PASSWORD : nullptr);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/clear", HTTP_POST, [] { table.clear(); server.send(200, "text/plain", "The list is empty. Counting starts again."); });
  server.begin();

  BLEDevice::init("");
  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new Listener, true);   // true: tell us every time, not only the first
  scan->setActiveScan(false);                               // listen only. Ask nobody anything
  scan->setInterval(192);                                   // of every 120 ms it listens for 40 ms,
  scan->setWindow(64);                                      // and leaves the rest of the radio to its Wi-Fi
  Serial.printf("\nTag Scan. Join the Wi-Fi \"%s\" and open http://192.168.4.1\nSend \"list\" to see the trackers here.\n", AP_NAME);
}

void loop() {
  server.handleClient();
  if (!listening) listen();
  const uint32_t now = upSeconds();
  Heard h;
  while (xQueueReceive(heardQueue, &h, 0) == pdTRUE) table.see(h.mac, (tags::Kind)h.kind, h.rssi, now);
  static uint32_t tidied = 0;
  if (now - tidied >= 60) { tidied = now; table.tidy(now); }

  // The light: on while a flagged tracker is near. A short flash every three seconds while any tracker is near.
  const bool flash = table.nearCount(now) && millis() % 3000 < 60;
  digitalWrite(PIN_LED, table.flaggedCount(now) > 0 || flash);

  if (Serial.available()) {
    String c = Serial.readStringUntil('\n');
    c.trim();
    if (c == "list") {
      Serial.printf("Listening for %lu min. %lu Bluetooth messages heard. %d trackers on the list.\n", (unsigned long)(now / 60), (unsigned long)messages, table.count);
      for (int i = 0; i < table.count; i++) {
        const tags::Tag &t = table.tag[i];
        Serial.printf("  %-22s ..%02x:%02x:%02x  heard in %u min  signal %d  last %lu s ago%s\n", kindName(t.kind), t.mac[3], t.mac[4], t.mac[5],
                      t.minutes, t.rssi, (unsigned long)(now - t.last), table.flagged(t, now) ? "  FLAGGED" : "");
      }
    } else if (c == "clear") {
      table.clear();
      Serial.println("The list is empty.");
    } else if (c.length()) {
      Serial.println("list | clear");
    }
  }
  delay(5);
}
