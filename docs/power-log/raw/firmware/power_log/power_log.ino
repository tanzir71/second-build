// Power Log: an ESP32 on a phone charger that writes down every power cut.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// It cannot see the power go. Once a minute it saves the time. When it starts again it compares
// that saved time with the time now, and the difference is the cut. The sums are in cut_logic.h.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "cut_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
powerlog::Log cuts;

uint32_t lastAlive = 0;         // the last time saved before this start
uint32_t blindBefore = 0;       // seconds earlier starts ran without learning the time
bool clockKnown = false;
const char *clockFrom = "none"; // "internet", "phone" or "none"
bool homeWifi = false;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static uint32_t timeNow() { return (uint32_t)time(nullptr); }

void saveCuts() {
  if (cuts.count) prefs.putBytes("cuts", cuts.cuts, cuts.bytes());
  else prefs.remove("cuts");
}

// The board has just learned the time. Was the power off before this start?
void onClock(const char *from) {
  clockKnown = true;
  clockFrom = from;
  const uint32_t now = timeNow();
  powerlog::Cut c;
  if (powerlog::cutAfterStart(lastAlive, now, upSeconds(), blindBefore, c)) {
    cuts.add(c);
    saveCuts();
    Serial.printf("Written down: no power for %lu minutes.\n", (unsigned long)(powerlog::secondsOff(c) / 60));
  }
  blindBefore = 0;
  prefs.putUInt("blind", 0);
  prefs.putUInt("alive", now);
  Serial.printf("The time comes from %s.\n", from);
}

String stateJson() {
  String s;
  s.reserve(96 + cuts.count * 36);
  s += "{\"now\":";
  s += clockKnown ? timeNow() : 0;
  s += ",\"up\":";
  s += upSeconds();
  s += ",\"clock\":\"";
  s += clockFrom;
  s += "\",\"cuts\":[";
  for (int i = 0; i < cuts.count; i++) {
    if (i) s += ',';
    s += '[';
    s += cuts.cuts[i].from;
    s += ',';
    s += cuts.cuts[i].to;
    s += ',';
    s += cuts.cuts[i].on;
    s += ']';
  }
  s += "]}";
  return s;
}

void startNetwork() {
  const String ssid = prefs.getString("ssid", "");
  homeWifi = ssid.length() > 0;
  WiFi.setHostname("powerlog");
  WiFi.mode(homeWifi ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(AP_NAME, strlen(AP_PASSWORD) >= 8 ? AP_PASSWORD : nullptr);
  if (homeWifi) {
    WiFi.setAutoReconnect(false);   // we try again ourselves, so its own Wi-Fi stays steady in between
    WiFi.begin(ssid.c_str(), prefs.getString("pass", "").c_str());
    configTime(0, 0, "pool.ntp.org", "time.google.com");   // the board keeps world time, the phone shows local time
  }
  if (MDNS.begin("powerlog")) MDNS.addService("http", "tcp", 80);   // http://powerlog.local on the home Wi-Fi

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  // The only thing a phone may change is the clock, and only while the board has none.
  server.on("/api/clock", HTTP_POST, [] {
    const uint32_t t = strtoul(server.arg("t").c_str(), nullptr, 10);
    if (clockKnown) return server.send(200, "text/plain", "I already know the time.");
    if (!powerlog::phoneTimeOk(t, lastAlive)) return server.send(400, "text/plain", "This phone's clock is behind the last time I saved. Check the phone's date and time.");
    const timeval tv = {(time_t)t, 0};
    settimeofday(&tv, nullptr);
    onClock("phone");
    server.send(200, "text/plain", "Clock set from this phone.");
  });
  server.begin();
}

// ---- set-up over USB ---------------------------------------------------------------
// The Wi-Fi password and the "clear" command only work with a cable, never over the network.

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
    Serial.printf("clock: %s, time %lu\nrunning for %lu seconds\npower cuts written down: %d\n", clockFrom, (unsigned long)(clockKnown ? timeNow() : 0),
                  (unsigned long)upSeconds(), cuts.count);
    Serial.printf("its own Wi-Fi: \"%s\", page http://192.168.4.1\n", AP_NAME);
    if (homeWifi) Serial.printf("home Wi-Fi: %s, page http://%s or http://powerlog.local\n", WiFi.status() == WL_CONNECTED ? "joined" : "NOT joined",
                                WiFi.localIP().toString().c_str());
    else Serial.println("home Wi-Fi: not set. Send \"wifi\" to set it.");
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name (empty = none):"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "clear") {
    cuts.count = 0;
    saveCuts();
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
  prefs.begin("powerlog", false);
  lastAlive = prefs.getUInt("alive", 0);
  blindBefore = prefs.getUInt("blind", 0);
  static uint8_t kept[sizeof(powerlog::Cut) * powerlog::MAX_CUTS];
  cuts.load(kept, prefs.getBytes("cuts", kept, sizeof kept));
  startNetwork();
  Serial.printf("\nPower Log. %d power cuts written down.\nSend \"status\" to see more.\n", cuts.count);
}

void loop() {
  server.handleClient();

  static uint32_t lastTick = 0, lastSave = 0, lastWifi = 0;
  const uint32_t up = upSeconds();
  if (up != lastTick) {            // once a second
    lastTick = up;
    if (!clockKnown && powerlog::realTime(timeNow())) onClock("internet");
    if (up - lastSave >= SAVE_EVERY) {
      lastSave = up;
      if (clockKnown) prefs.putUInt("alive", timeNow());
      else prefs.putUInt("blind", blindBefore + up);   // running, but we do not know what time it is
    }
    digitalWrite(PIN_LED, !clockKnown && (up & 1));    // blinking means: open my page so I learn the time
  }

  if (homeWifi && WiFi.status() != WL_CONNECTED && millis() - lastWifi > 30000) {
    lastWifi = millis();
    WiFi.reconnect();
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
