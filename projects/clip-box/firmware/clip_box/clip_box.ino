// Clip Box: an ESP32 on your home Wi-Fi that carries a text from one of your devices to another.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// Paste a link or a note on the phone, open the same page on the computer, copy it there.
// The texts live in the board's memory only. Pull the plug and they are gone.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "clip_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
clip::Box box;
String wifiName;
uint32_t ledUntil = 0;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

void sendState() {
  static char text[clip::MAX_BYTES * 6 + 4];
  const uint32_t now = upSeconds();
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("{\"clips\":[");
  for (int i = 0; i < box.count; i++) {
    if (!clip::jsonText(box.clips[i].text, text, sizeof text)) continue;
    server.sendContent(i ? ",{\"text\":" : "{\"text\":");
    server.sendContent(text);
    server.sendContent(",\"ago\":" + String(now - box.clips[i].at) + "}");
  }
  server.sendContent("],\"room\":" + String(clip::MAX_CLIPS) + ",\"most\":" + String(clip::MAX_BYTES) + ",\"forget\":" + String(FORGET_AFTER_HOURS) + "}");
  server.sendContent("");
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://clipbox.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("texts in the box: %d\n", box.count);      // how many, not what they say
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "clear") {
    box.clear();
    Serial.println("The box is empty.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | clear | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("clipbox", false);
  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("clipbox");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("clipbox")) MDNS.addService("http", "tcp", 80);

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", sendState);
  server.on("/api/put", HTTP_POST, [] {
    const String text = server.arg("text");
    if (!box.put(text.c_str(), text.length(), upSeconds())) return server.send(400, "text/plain", "There was no text.");
    digitalWrite(PIN_LED, HIGH);
    ledUntil = millis() + 300;
    server.send(200, "text/plain", text.length() > (size_t)clip::MAX_BYTES ? "It is in the box, cut to the first 2,000 bytes." : "It is in the box.");
  });
  server.on("/api/remove", HTTP_POST, [] {
    if (!server.hasArg("i") || !box.remove(server.arg("i").toInt())) return server.send(400, "text/plain", "That text is gone already.");
    server.send(200, "text/plain", "Removed.");
  });
  server.on("/api/clear", HTTP_POST, [] { box.clear(); server.send(200, "text/plain", "The box is empty."); });
  server.begin();
  Serial.println("\nClip Box. Send \"status\" to see its address.");
}

void loop() {
  server.handleClient();
  const bool wifi = WiFi.status() == WL_CONNECTED;
  if (ledUntil) {
    if ((int32_t)(millis() - ledUntil) >= 0) { ledUntil = 0; digitalWrite(PIN_LED, LOW); }
  } else {
    digitalWrite(PIN_LED, !wifi && (millis() / 500) % 2);    // blinking: no Wi-Fi
  }
  static uint32_t lastJoin = 0, tidied = 0;
  if (wifiName.length() && !wifi && millis() - lastJoin > 30000) { lastJoin = millis(); WiFi.reconnect(); }
  const uint32_t now = upSeconds();
  if (FORGET_AFTER_HOURS && now - tidied >= 60) {             // once a minute: throw away what is too old
    tidied = now;
    while (box.count && now - box.clips[box.count - 1].at >= (uint32_t)(FORGET_AFTER_HOURS) * 3600) box.remove(box.count - 1);
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
