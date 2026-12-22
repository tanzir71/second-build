// Plant Water: waters one pot when its soil is dry, and stops when the water does not arrive.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// A soil sensor in the pot, a small pump in a jar of water, a relay between them. The watering
// works with no Wi-Fi. With Wi-Fi the board also has a page at plantwater.local.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "water_logic.h"
#include "page.h"

#define BOOT_BUTTON 0

Preferences prefs;
WebServer server(80);
water::Settings set;
water::Brain brain;
water::Median middle;
String wifiName, key;
int raw = -1, moisture = -1;
uint8_t hours[24];            // the soil at the end of each of the last 24 hours, 255 for unknown
uint8_t cuts = 0;                // starts of the pump, in a row, that ended with the board losing its power

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

// A clock inside the chip that switches the pump off even when the rest of the program is stuck.
esp_timer_handle_t cutOff;
void forceOff(void *) { digitalWrite(PIN_PUMP, RELAY_ON_HIGH == 1 ? LOW : HIGH); }

// The only place that switches the pump on. Off is the state it rests in.
void pump(bool on) {
  static bool is = false;
  if (on && !is) {
    prefs.putBool("run", true);                                                  // noted before the pump gets power
    esp_timer_stop(cutOff);
    esp_timer_start_once(cutOff, (uint64_t)(set.seconds + 2) * 1000000);
  }
  digitalWrite(PIN_PUMP, on == (RELAY_ON_HIGH == 1) ? HIGH : LOW);
  if (!on && is) {                                                               // it ran to its end: the power held
    prefs.putBool("run", false);
    if (cuts) { cuts = 0; prefs.putUChar("cuts", 0); }
  }
  is = on;
}

void goOn() {
  cuts = 0;
  prefs.putUChar("cuts", 0);
  brain.goOn();
}

void saveSettings() { prefs.putBytes("set", &set, sizeof set); }

int readSoil() {
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(PIN_SOIL);
  return (int)(sum / 16);
}

const char *answerText(water::Answer a) {
  return a == water::STARTED ? "The pump runs now." : a == water::PUMP_IS_ON ? "The pump is running already." : "Enough for today. It has reached the most waterings you allow in 24 hours.";
}

String stateJson() {
  const uint32_t now = upSeconds();
  String j = "{\"moisture\":" + String(moisture) + ",\"raw\":" + String(raw) + ",\"state\":" + String((int)brain.state) + ",\"fault\":" + String((int)brain.fault) +
             ",\"calibrated\":" + String(water::calibrated(set) ? "true" : "false") + ",\"below\":" + String(set.below) + ",\"seconds\":" + String(set.seconds) +
             ",\"gap\":" + String(set.gapMinutes) + ",\"max\":" + String(set.maxPerDay) + ",\"today\":" + String(brain.inLastDay(now)) + ",\"wait\":" + String(brain.waitLeft(set, now)) + ",\"cuts\":" + String(cuts) + ",\"total\":" + String(brain.total) +
             ",\"up\":" + String(now) + ",\"hours\":[";
  for (int i = 0; i < 24; i++) j += String(i ? "," : "") + String(hours[i] == 255 ? -1 : (int)hours[i]);
  j += "],\"log\":[";
  for (int i = 0; i < brain.logged; i++)
    j += String(i ? "," : "") + "{\"ago\":" + String(now - brain.log[i].at) + ",\"before\":" + String((int)brain.log[i].before) + ",\"hand\":" + String(brain.log[i].byHand ? "true" : "false") + "}";
  return j + "]}";
}

bool keyOk() {
  if (server.arg("key") == key) return true;
  server.send(403, "text/plain", "Wrong key. The board shows its key over USB when you send: status");
  return false;
}

String askUser(const char *question) {
  if (brain.pumpOn()) { brain.state = water::SOAKING; brain.until = upSeconds() + 60; }   // nothing runs while it waits for an answer
  pump(false);
  Serial.print(question);
  Serial.print(" ");
  String s;
  for (;;) {
    feedLoopWDT();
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
  const long n = c.indexOf(' ') > 0 ? c.substring(c.indexOf(' ') + 1).toInt() : 0;
  if (c == "status") {
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. The watering works without it. Send \"wifi\" for the page.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://plantwater.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key: %s\nsensor reads: %d", key.c_str(), raw);
    if (moisture >= 0) Serial.printf(", soil: %d %%\n", moisture);
    else Serial.println(water::calibrated(set) ? ". That is not a reading: check the three wires of the sensor." : ". Not set up yet: send dry, then wet.");
    Serial.printf("dry mark: %u, wet mark: %u\n", set.dryRaw, set.wetRaw);
    Serial.printf("waters below %u %%, for %u seconds, at most every %u minutes and %u times in 24 hours\n", set.below, set.seconds, set.gapMinutes, set.maxPerDay);
    if (cuts) Serial.printf("The board started again %u time(s) while the pump ran. Most often the pump takes more power than the charger gives.\n", cuts);
    Serial.printf("now: %s\n", brain.fault == water::POWER ? "STOPPED. The board started again twice while the pump ran. Use a stronger charger and a short cable, or give the pump its own batteries. Then send: go"
                               : brain.fault == water::NO_EFFECT ? "STOPPED. Three waterings did not make the soil wetter. Look at the tank and the tube, then send: go"
                               : brain.fault == water::SENSOR ? "waiting for the sensor"
                               : brain.state == water::PUMPING ? "the pump runs" : brain.state == water::SOAKING ? "letting the water spread" : "watching");
    Serial.printf("waterings: %lu since it started, %d in the last 24 hours\n", (unsigned long)brain.total, brain.inLastDay(upSeconds()));
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "dry" || c == "wet") {
    if (raw < water::RAW_LOW || raw > water::RAW_HIGH) { Serial.printf("Not saved. The sensor reads %d, and that is not a reading. Check its three wires.\n", raw); return; }
    if (c == "dry") set.dryRaw = (uint16_t)raw; else set.wetRaw = (uint16_t)raw;
    saveSettings();
    Serial.printf("Saved: %s is %d.\n", c.c_str(), raw);
    if (!water::calibrated(set)) Serial.println("The two marks are too close, or the wrong way round. Dry is the sensor in the air. Wet is the sensor in a glass of water, up to the line.");
  } else if (c.startsWith("below ")) {
    Serial.println(water::setBelow(set, n) ? "Saved." : "Not saved. Give a number from 5 to 90.");
    saveSettings();
  } else if (c.startsWith("seconds ")) {
    Serial.println(water::setSeconds(set, n) ? "Saved." : "Not saved. Give a number from 1 to 30.");
    saveSettings();
  } else if (c.startsWith("gap ")) {
    Serial.println(water::setGap(set, n) ? "Saved." : "Not saved. Give minutes, from 10 to 1440.");
    saveSettings();
  } else if (c.startsWith("most ")) {
    Serial.println(water::setMaxPerDay(set, n) ? "Saved." : "Not saved. Give a number from 1 to 12.");
    saveSettings();
  } else if (c == "water") {
    Serial.println(answerText(brain.byHand(set, upSeconds(), moisture)));
  } else if (c == "go") {
    goOn();
    Serial.println("It goes on.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | dry | wet | below 35 | seconds 5 | gap 60 | most 6 | water | go | restart");
  }
}

void setup() {
  digitalWrite(PIN_PUMP, RELAY_ON_HIGH == 1 ? LOW : HIGH);      // off, before the pin starts to drive
  pinMode(PIN_PUMP, OUTPUT);
  esp_timer_create_args_t timer = {};
  timer.callback = forceOff;
  timer.name = "pump off";
  esp_timer_create(&timer, &cutOff);
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_SOIL, ADC_11db);
  Serial.begin(115200);
  memset(hours, 255, sizeof hours);
  prefs.begin("plantwater", false);
  if (prefs.getBytesLength("set") == sizeof set) prefs.getBytes("set", &set, sizeof set);
  else set.dryRaw = set.wetRaw = 0;                             // a new board waters nothing until you have shown it dry and wet
  cuts = prefs.getUChar("cuts", 0);
  if (prefs.getBool("run", false)) {                            // the pump was running when the board last stopped
    prefs.putBool("run", false);
    if (cuts < 200) prefs.putUChar("cuts", ++cuts);
  }
  if (cuts >= 2) brain.powerFault();
  brain.justStarted(set, 0);
  wifiName = prefs.getString("ssid", "");
  key = prefs.getString("key", "");
  if (key.length() != 6) {
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  enableLoopWDT();              // if the program ever hangs, the board starts again, and a start is always "pump off"

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("plantwater");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("plantwater")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/water", HTTP_POST, [] {
    if (!keyOk()) return;
    const water::Answer a = brain.byHand(set, upSeconds(), moisture);
    server.send(a == water::STARTED ? 200 : 409, "text/plain", answerText(a));
  });
  server.on("/api/go", HTTP_POST, [] {
    if (!keyOk()) return;
    goOn();
    server.send(200, "text/plain", "It goes on.");
  });
  server.on("/api/set", HTTP_POST, [] {
    if (!keyOk()) return;
    water::Settings fresh = set;
    if (!water::setBelow(fresh, server.arg("below").toInt())) return server.send(400, "text/plain", "\"Water below\" has to be from 5 to 90.");
    if (!water::setSeconds(fresh, server.arg("seconds").toInt())) return server.send(400, "text/plain", "The seconds have to be from 1 to 30.");
    if (!water::setGap(fresh, server.arg("gap").toInt())) return server.send(400, "text/plain", "The minutes between waterings have to be from 10 to 1440.");
    if (!water::setMaxPerDay(fresh, server.arg("max").toInt())) return server.send(400, "text/plain", "The most in 24 hours has to be from 1 to 12.");
    set = fresh;
    saveSettings();
    server.send(200, "text/plain", "Saved.");
  });
  server.begin();
  Serial.println("\nPlant Water. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 200) typed += c;
  }
  server.handleClient();

  static uint32_t lastSecond = 0, lastHour = 0, pressedAt = 0;
  const uint32_t now = upSeconds();
  if (now != lastSecond) {
    lastSecond = now;
    middle.add(readSoil());
    raw = middle.value();
    moisture = middle.full() ? water::percent(set, raw) : -1;     // nine seconds of readings before it believes any
    brain.tick(set, now, moisture);
    if (now - lastHour >= 3600) {
      lastHour = now;
      memmove(hours, hours + 1, 23);
      hours[23] = moisture < 0 ? 255 : (uint8_t)moisture;
    }
  }
  // the BOOT button waters by hand: hold it for a second
  if (digitalRead(BOOT_BUTTON) == LOW) {
    if (!pressedAt) pressedAt = millis();
    else if (pressedAt != 1 && millis() - pressedAt > 1000) { brain.byHand(set, now, moisture); pressedAt = 1; }
  } else {
    pressedAt = 0;
  }
  // belt and braces: whatever the rules say, the pump never runs longer than the longest allowed time
  static bool was = false;
  static uint32_t since = 0;
  bool on = brain.pumpOn();
  if (on && !was) since = now;
  if (on && now - since > 32) { on = false; brain.state = water::SOAKING; brain.until = now + 60; }
  was = on;
  pump(on);

  const uint32_t ms = millis();
  const bool light = on || ((brain.fault == water::NO_EFFECT || brain.fault == water::POWER) && (ms / 150) % 2) || (brain.fault == water::SENSOR && (ms / 1000) % 2);
  digitalWrite(PIN_LED, light ? HIGH : LOW);
  delay(5);
}
