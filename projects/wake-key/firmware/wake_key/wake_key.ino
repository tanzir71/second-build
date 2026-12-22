// Wake Key: an ESP32 on your home Wi-Fi that switches your computer on when you ask from a phone.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// It sends the "magic packet" that a sleeping computer listens for. The computer has to be on a
// network cable and has to have "Wake on LAN" switched on. The guide shows where.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include "config.h"
#include "wake_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
WiFiUDP udp;
wake::List list;
String wifiName, key;
uint32_t ledUntil = 0;

void saveList() {
  static char text[wake::MAX_PCS * (wake::MAX_NAME + 20) + 1];
  list.write(text, sizeof text);
  prefs.putString("pcs", text);
}

// Sends the message to everybody on this network. Only the computer with that address reacts.
bool wakeUp(const uint8_t mac[6]) {
  if (WiFi.status() != WL_CONNECTED) return false;
  uint8_t packet[wake::PACKET];
  wake::magicPacket(mac, packet);
  const IPAddress here(wake::broadcastOf((uint32_t)WiFi.localIP(), (uint32_t)WiFi.subnetMask()));
  const IPAddress all(255, 255, 255, 255);
  bool sent = false;
  for (int n = 0; n < SEND_TIMES; n++) {
    for (const IPAddress &to : {here, all}) {
      if (udp.beginPacket(to, 9)) {            // port 9 is the usual one. The computer does not care
        udp.write(packet, sizeof packet);
        sent |= udp.endPacket() == 1;
      }
    }
    delay(40);
  }
  digitalWrite(PIN_LED, HIGH);
  ledUntil = millis() + 600;
  return sent;
}

String stateJson() {
  String s = "{\"pcs\":[";
  for (int i = 0; i < list.count; i++) {
    char mac[18];
    wake::macText(list.pc[i].mac, mac);
    if (i) s += ',';
    s += "{\"name\":\"";
    s += list.pc[i].name;
    s += "\",\"mac\":\"";
    s += mac;
    s += "\"}";
  }
  s += "],\"room\":";
  s += wake::MAX_PCS - list.count;
  s += '}';
  return s;
}

bool keyOk() {
  if (server.arg("key") == key) return true;
  server.send(403, "text/plain", "Wrong key. The board shows its key over USB when you send: status");
  return false;
}

String askUser(const char *question) {
  Serial.print(question);
  Serial.print(" ");
  String s;
  for (;;) {
    if (!Serial.available()) { delay(10); continue; }
    const char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') break;
    s += c;
  }
  s.trim();
  Serial.println();
  return s;
}

void usbCommand(String c) {
  c.trim();
  if (c == "status") {
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. Send \"wifi\" to set it.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://wakekey.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key for changes: %s\ncomputers: %d\n", key.c_str(), list.count);
    for (int i = 0; i < list.count; i++) {
      char mac[18];
      wake::macText(list.pc[i].mac, mac);
      Serial.printf("  %d  %s  %s\n", i + 1, list.pc[i].name, mac);
    }
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c.startsWith("wake ")) {
    const int i = c.substring(5).toInt() - 1;
    if (i < 0 || i >= list.count) Serial.println("No such computer. Send \"status\" for the numbers.");
    else Serial.println(wakeUp(list.pc[i].mac) ? "Sent." : "Not sent: no Wi-Fi.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | wake 1 | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("wakekey", false);
  list.read(prefs.getString("pcs", "").c_str());
  key = prefs.getString("key", "");
  if (key.length() != 6) {                      // made once, on the first start
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("wakekey");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("wakekey")) MDNS.addService("http", "tcp", 80);

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  // Anyone on your Wi-Fi may wake a computer on the list. Changing the list needs the key.
  server.on("/api/wake", HTTP_POST, [] {
    const int i = server.arg("i").toInt();
    if (i < 0 || i >= list.count || !server.hasArg("i")) return server.send(400, "text/plain", "No such computer.");
    if (!wakeUp(list.pc[i].mac)) return server.send(503, "text/plain", "Not sent: the board has no Wi-Fi.");
    server.send(200, "text/plain", String("Sent to ") + list.pc[i].name + ". Give it half a minute.");
  });
  server.on("/api/add", HTTP_POST, [] {
    if (!keyOk()) return;
    if (!list.add(server.arg("name").c_str(), server.arg("mac").c_str()))
      return server.send(400, "text/plain", list.count == wake::MAX_PCS ? "The list is full: eight computers." : "Give a short name, and an address of 12 letters and digits, like 3C:52:82:4A:10:9F");
    saveList();
    server.send(200, "text/plain", "Added.");
  });
  server.on("/api/remove", HTTP_POST, [] {
    if (!keyOk()) return;
    if (!list.remove(server.arg("i").toInt())) return server.send(400, "text/plain", "No such computer.");
    saveList();
    server.send(200, "text/plain", "Removed.");
  });
  server.begin();
  Serial.printf("\nWake Key. %d computers on the list.\nSend \"status\" to see more.\n", list.count);
}

void loop() {
  server.handleClient();
  static uint32_t lastJoin = 0;
  const bool wifi = WiFi.status() == WL_CONNECTED;
  if (ledUntil) {
    if ((int32_t)(millis() - ledUntil) >= 0) { ledUntil = 0; digitalWrite(PIN_LED, LOW); }
  } else {
    digitalWrite(PIN_LED, !wifi && (millis() / 500) % 2);    // blinking: no Wi-Fi
  }
  if (wifiName.length() && !wifi && millis() - lastJoin > 30000) {
    lastJoin = millis();
    WiFi.reconnect();
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
