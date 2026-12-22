// Time Switch: switches a low-voltage thing on and off at times you set, with no app and no cloud.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// An ESP32 and a relay module on three push-on wires. The board gets the time from the internet,
// keeps up to ten times a week, and has a page at timeswitch.local. Low voltage only: never mains.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <time.h>

#include "config.h"
#include "switch_logic.h"
#include "page.h"

#define BOOT_BUTTON 0

Preferences prefs;
WebServer server(80);
timesw::Plan plan;
timesw::Switch sw;
String wifiName, key;
long zoneMinutes = 360;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

// All minutes since 1970 in local time, or -1 while the clock is not set.
long nowMinute() {
  const time_t t = time(nullptr);
  if (t < 1600000000) return -1;                      // the clock still stands at 1970
  return (long)((t + zoneMinutes * 60) / 60);
}

void relay(bool on) { digitalWrite(PIN_RELAY, on == (RELAY_ON_HIGH == 1) ? HIGH : LOW); }
void savePlan() { prefs.putBytes("plan", &plan, sizeof plan); }

String clockText(long minute) {
  static const char *DAYS[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  if (minute < 0) return "not set";
  const long wm = timesw::Switch::weekMinute(minute);
  char b[16];
  snprintf(b, sizeof b, "%s %02ld:%02ld", DAYS[wm / 1440], wm % 1440 / 60, wm % 60);
  return b;
}

String stateJson() {
  const long m = nowMinute();
  long in = 0;
  bool nextOn = false;
  const bool has = m >= 0 && timesw::coming(plan, timesw::Switch::weekMinute(m), in, nextOn);
  String j = "{\"on\":" + String(sw.on ? "true" : "false") + ",\"hand\":" + String(sw.byHand ? "true" : "false") + ",\"clock\":\"" + clockText(m) + "\",\"set\":" + String(m >= 0 ? "true" : "false") +
             ",\"left\":" + String(sw.offAt >= 0 && m >= 0 ? sw.offAt - m : -1) + ",\"next\":" + String(has ? in : -1) + ",\"nextOn\":" + String(nextOn ? "true" : "false") +
             ",\"zone\":" + String(zoneMinutes) + ",\"room\":" + String(timesw::MAX_RULES - plan.n) + ",\"rules\":[";
  for (int i = 0; i < plan.n; i++)
    j += String(i ? "," : "") + "{\"minute\":" + String(plan.r[i].minute) + ",\"days\":" + String(plan.r[i].days) + ",\"on\":" + String(plan.r[i].on ? "true" : "false") + "}";
  return j + "]}";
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://timeswitch.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key: %s\nclock: %s (zone %+.2f hours)\nnow: %s%s\ntimes in the list: %d\n", key.c_str(), clockText(nowMinute()).c_str(), zoneMinutes / 60.0, sw.on ? "ON" : "off", sw.byHand ? ", by hand" : "", plan.n);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c.startsWith("zone ")) {
    String z = c.substring(5);
    z.trim();
    if (!timesw::readZone(z.c_str(), zoneMinutes)) { Serial.println("Not saved. Give hours east of Greenwich, such as: zone 6   or: zone 5.5   or: zone -3"); return; }
    prefs.putLong("zone", zoneMinutes);
    Serial.printf("Saved. The clock now says %s.\n", clockText(nowMinute()).c_str());
  } else if (c == "on" || c == "off") {
    sw.set(c == "on");
    Serial.println(c == "on" ? "On, until the next time in the list." : "Off, until the next time in the list.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | zone 6 | on | off | restart");
  }
}

void setup() {
  digitalWrite(PIN_RELAY, RELAY_ON_HIGH == 1 ? LOW : HIGH);     // off, before the pin starts to drive
  pinMode(PIN_RELAY, OUTPUT);
  relay(false);
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  prefs.begin("timeswitch", false);
  timesw::Plan stored;
  if (prefs.getBytesLength("plan") == sizeof stored && prefs.getBytes("plan", &stored, sizeof stored) == sizeof stored && timesw::sound(stored)) plan = stored;
  timesw::readZone(ZONE_HOURS, zoneMinutes);
  zoneMinutes = prefs.getLong("zone", zoneMinutes);
  if (zoneMinutes < -720 || zoneMinutes > 840) zoneMinutes = 360;
  wifiName = prefs.getString("ssid", "");
  key = prefs.getString("key", "");
  if (key.length() != 6) {
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("timeswitch");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  configTime(0, 0, TIME_SERVER_1, TIME_SERVER_2);             // the clock runs in world time; the zone is added when it is read
  if (MDNS.begin("timeswitch")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/switch", HTTP_POST, [] {
    if (!keyOk()) return;
    const String to = server.arg("to");
    if (server.hasArg("minutes")) {
      if (!sw.onFor(nowMinute(), server.arg("minutes").toInt())) return server.send(400, "text/plain", nowMinute() < 0 ? "The clock is not set yet, so it cannot count the minutes." : "Give 1 to 720 minutes.");
      return server.send(200, "text/plain", "On. It switches off by itself.");
    }
    if (to != "on" && to != "off" && to != "toggle") return server.send(400, "text/plain", "Say to=on, to=off or to=toggle.");
    sw.set(to == "on" || (to == "toggle" && !sw.on));
    server.send(200, "text/plain", sw.on ? "On, until the next time in the list." : "Off, until the next time in the list.");
  });
  server.on("/api/add", HTTP_POST, [] {
    if (!keyOk()) return;
    const long minute = timesw::readTime(server.arg("time").c_str());
    if (minute < 0) return server.send(400, "text/plain", "Give the time as hours and minutes, such as 18:30.");
    if (plan.n >= timesw::MAX_RULES) return server.send(400, "text/plain", "The list is full. Remove a time first.");
    if (!timesw::addRule(plan, minute, server.arg("days").toInt(), server.arg("to") == "on")) return server.send(400, "text/plain", "Pick at least one day. A day can have only one order for the same minute.");
    savePlan();
    server.send(200, "text/plain", "Added.");
  });
  server.on("/api/remove", HTTP_POST, [] {
    if (!keyOk()) return;
    if (!server.hasArg("i") || !timesw::removeRule(plan, server.arg("i").toInt())) return server.send(400, "text/plain", "That time is not in the list any more.");
    savePlan();
    server.send(200, "text/plain", "Removed.");
  });
  server.begin();
  Serial.println("\nTime Switch. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 200) typed += c;
  }
  server.handleClient();

  static uint32_t lastTick = 0, pressedAt = 0;
  const uint32_t ms = millis();
  if (ms - lastTick >= 2000) { lastTick = ms; sw.tick(plan, nowMinute()); }
  // the BOOT button switches by hand
  if (digitalRead(BOOT_BUTTON) == LOW) {
    if (!pressedAt) pressedAt = ms | 1;
    else if (pressedAt != 1 && ms - pressedAt > 60) { sw.set(!sw.on); pressedAt = 1; }
  } else if (pressedAt == 1 || (pressedAt && ms - pressedAt > 60)) {
    pressedAt = 0;
  }
  relay(sw.on);
  const bool lost = WiFi.status() != WL_CONNECTED || nowMinute() < 0;
  digitalWrite(PIN_LED, lost ? ((ms / 500) % 2 ? HIGH : LOW) : (sw.on ? HIGH : LOW));    // blinking: no Wi-Fi or no clock. Steady: the switch is on
  delay(5);
}
