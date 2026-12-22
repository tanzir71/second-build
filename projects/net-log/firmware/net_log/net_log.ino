// Net Log: an ESP32 on your home Wi-Fi that writes down every time the internet stops.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// Every 30 seconds it tries to reach two well-known servers. Two failed tries in a row start an
// outage. It also notes whether the Wi-Fi itself was gone, or only the line behind the router.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <time.h>

#include "config.h"
#include "down_logic.h"
#include "page.h"

enum { WIFI_GONE = 1, INTERNET_GONE = 2 };

Preferences prefs;
WebServer server(80);
downlog::Log outages;
downlog::Track line;
bool joinedOnce = false;     // nothing is written down before the first time the Wi-Fi works
bool clockKnown = false;
String wifiName;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static uint32_t timeNow() {
  const uint32_t t = (uint32_t)time(nullptr);
  return t >= downlog::REAL_TIME ? t : 0;
}

void saveList() {
  if (outages.count) prefs.putBytes("list", outages.list, outages.bytes());
  else prefs.remove("list");
}

// One answer from either server is enough. Port 53 is open on both, day and night.
bool internetWorks() {
  static const IPAddress far[] = {IPAddress(1, 1, 1, 1), IPAddress(8, 8, 8, 8)};
  for (const IPAddress &ip : far) {
    WiFiClient c;
    if (c.connect(ip, 53, 2500)) {
      c.stop();
      return true;
    }
  }
  return false;
}

String stateJson() {
  String s;
  s.reserve(128 + outages.count * 30);
  s += "{\"now\":";
  s += timeNow();
  s += ",\"up\":";
  s += upSeconds();
  s += ",\"every\":";
  s += CHECK_EVERY;
  s += ",\"down\":";
  s += line.downFor(upSeconds());
  s += ",\"waiting\":";
  s += outages.waiting;
  s += ",\"list\":[";
  for (int i = 0; i < outages.count; i++) {
    if (i) s += ',';
    s += '[';
    s += outages.list[i].from;
    s += ',';
    s += outages.list[i].to;
    s += ',';
    s += outages.list[i].what;
    s += ']';
  }
  s += "]}";
  return s;
}

// ---- set-up over USB: the Wi-Fi password never travels over the network ---------------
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://netlog.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("clock: %s\ninternet: %s\noutages written down: %d\n", clockKnown ? "set" : "not set yet", line.down ? "DOWN" : "working, or not checked yet", outages.count);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "clear") {
    outages.count = 0;
    saveList();
    Serial.println("The list is empty now.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | clear | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("netlog", false);
  static uint8_t kept[sizeof(downlog::Outage) * downlog::MAX_OUTAGES];
  outages.load(kept, prefs.getBytes("list", kept, sizeof kept));

  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("netlog");
  if (wifiName.length()) {
    WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
    configTime(0, 0, "pool.ntp.org", "time.google.com");   // world time. The page shows it in your own time
  }
  if (MDNS.begin("netlog")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.begin();
  Serial.printf("\nNet Log. %d outages written down.\nSend \"status\" to see more.\n", outages.count);
}

void loop() {
  server.handleClient();

  static uint32_t lastTick = 0, lastCheck = 0, lastJoin = 0;
  const uint32_t up = upSeconds();
  if (up != lastTick) {            // once a second
    lastTick = up;
    const bool wifi = WiFi.status() == WL_CONNECTED;
    if (wifi) joinedOnce = true;
    if (!clockKnown && timeNow()) {
      clockKnown = true;
      if (outages.clockKnown(up, timeNow())) saveList();
    }
    if (joinedOnce && up - lastCheck >= CHECK_EVERY) {
      lastCheck = up;
      downlog::Ended e;
      if (line.check(wifi && internetWorks(), up, wifi ? INTERNET_GONE : WIFI_GONE, e)) {
        if (outages.ended(e, upSeconds(), timeNow())) saveList();
        Serial.printf("Written down: no internet for %lu minutes.\n", (unsigned long)((e.toUp - e.fromUp) / 60));
      }
    }
    // steady light: the internet is down. Slow blink: no Wi-Fi name yet, or the Wi-Fi never answered.
    digitalWrite(PIN_LED, line.down || (!joinedOnce && (up & 1)));
    if (wifiName.length() && !wifi && millis() - lastJoin > 30000) {
      lastJoin = millis();
      WiFi.reconnect();
    }
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
