// Air Map: an ESP32 that shows which Wi-Fi channels around you are crowded, and which one to pick.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// It only listens for the names that every router calls out. It joins nothing and sends nothing
// to other networks. It makes its own small Wi-Fi so that a phone can read the result.
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "channel_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
air::Net nets[air::MAX_NETS];
String names[air::MAX_NETS];
int found = 0;
air::Map chart;
String mine;                 // the name of your own network, if you told the board
uint32_t lookedAt = 0;       // seconds since start, 0 = never
bool looking = false;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

int myPlace() {
  if (!mine.length()) return -1;
  int place = -1;
  for (int i = 0; i < found; i++) if (names[i] == mine && (place < 0 || nets[i].rssi > nets[place].rssi)) place = i;
  return place;
}

void startLook() {
  if (looking) return;
  looking = true;
  digitalWrite(PIN_LED, HIGH);
  WiFi.scanNetworks(true, true, false, 220);   // in the background, hidden networks too, 220 ms a channel
}

void endLook(int n) {
  found = 0;
  for (int i = 0; i < n && found < air::MAX_NETS; i++) {
    if (WiFi.SSID(i) == AP_NAME) continue;     // that is this board
    nets[found].channel = (uint8_t)WiFi.channel(i);
    nets[found].rssi = (int8_t)WiFi.RSSI(i);
    names[found] = WiFi.SSID(i);
    found++;
  }
  WiFi.scanDelete();
  chart.fill(nets, found, myPlace());
  lookedAt = upSeconds() ? upSeconds() : 1;
  looking = false;
  digitalWrite(PIN_LED, LOW);
}

String jsonText(const String &s) {
  String out = "\"";
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((unsigned char)c < 0x20) out += ' ';
    else out += c;
  }
  return out + "\"";
}

String stateJson() {
  const int me = myPlace(), now = me >= 0 ? nets[me].channel : 0;
  String s;
  s.reserve(256 + found * 60);
  s += "{\"looking\":";
  s += looking ? "true" : "false";
  s += ",\"ago\":";
  s += lookedAt ? (long)(upSeconds() - lookedAt) : -1L;
  s += ",\"mine\":";
  s += jsonText(mine);
  s += ",\"now\":";
  s += now;
  s += ",\"best\":";
  s += lookedAt ? chart.best(now) : 0;
  s += ",\"move\":";
  s += lookedAt && chart.worthMoving(now) ? "true" : "false";
  s += ",\"score\":[";
  for (int c = 1; c <= air::CHANNELS; c++) { if (c > 1) s += ','; s += chart.score[c]; }
  s += "],\"count\":[";
  for (int c = 1; c <= air::CHANNELS; c++) { if (c > 1) s += ','; s += chart.count[c]; }
  s += "],\"nets\":[";
  for (int i = 0; i < found; i++) {
    if (i) s += ',';
    s += '[';
    s += jsonText(names[i]);
    s += ',';
    s += nets[i].channel;
    s += ',';
    s += nets[i].rssi;
    s += ']';
  }
  s += "]}";
  return s;
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("airmap", false);
  mine = prefs.getString("mine", "");
  WiFi.mode(WIFI_AP_STA);                       // its own Wi-Fi for the phone, and a listener
  WiFi.softAP(AP_NAME, strlen(AP_PASSWORD) >= 8 ? AP_PASSWORD : nullptr);
  WiFi.disconnect();                            // the listener joins nothing

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/look", HTTP_POST, [] { startLook(); server.send(200, "text/plain", "Looking. It takes about four seconds."); });
  server.on("/api/mine", HTTP_POST, [] {
    mine = server.arg("name").substring(0, 32);
    prefs.putString("mine", mine);
    chart.fill(nets, found, myPlace());
    server.send(200, "text/plain", mine.length() ? "Saved." : "Forgotten.");
  });
  server.begin();
  Serial.printf("\nAir Map. Join the Wi-Fi \"%s\" and open http://192.168.4.1\nSend \"look\" to see the channels here.\n", AP_NAME);
  startLook();
}

void loop() {
  server.handleClient();
  if (looking) {
    const int n = WiFi.scanComplete();
    if (n >= 0) endLook(n);
    else if (n == WIFI_SCAN_FAILED) { looking = false; digitalWrite(PIN_LED, LOW); }
  } else if (upSeconds() - lookedAt >= LOOK_EVERY) {
    startLook();
  }
  if (Serial.available()) {
    String c = Serial.readStringUntil('\n');
    c.trim();
    if (c == "look") {
      if (!lookedAt) Serial.println("Still looking. Ask again in a few seconds.");
      else {
        const int me = myPlace(), now = me >= 0 ? nets[me].channel : 0;
        for (int ch = 1; ch <= air::CHANNELS; ch++) Serial.printf("channel %2d: %d networks on it, crowding %d\n", ch, chart.count[ch], chart.score[ch]);
        Serial.printf("%d networks. The quietest of 1, 6 and 11 is channel %d.\n", found, chart.best(now));
      }
      startLook();
    } else if (c.length()) {
      Serial.println("look");
    }
  }
  delay(5);
}
