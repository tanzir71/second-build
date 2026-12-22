/*
  Pond Watch: watches a fish pond and runs the air pump through the night.
  Board: ESP32 DevKit V1 ("ESP32 Dev Module"). Core: esp32 3.3 by Espressif.
  Libraries: OneWire, DallasTemperature.
  MIT licence. Compiled and logic-tested. NOT YET TESTED ON A REAL POND.
*/
#include <DallasTemperature.h>
#include <LittleFS.h>
#include <OneWire.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_random.h>
#include <esp_task_wdt.h>

#include "aerator_logic.h"
#include "clock.h"
#include "config.h"
#include "page.h"

OneWire oneWire(PIN_TEMP);
DallasTemperature probes(&oneWire);
Preferences prefs;
WebServer server(80);
Aerator aerator;
PondRules rules;

struct Settings {
  float hot = 38, cold = 18;
  bool oxygenFitted = false;
  float oxygenCalMv = 0, oxygenCalC = 25;
  String ssid, pass, topic, key;
  uint64_t topProbe = 0;
} cfg;

struct Reading {
  float top = NAN, deep = NAN, oxygen = NAN, oxygenMv = NAN, battery = NAN;
  bool levelLow = false;
} pond;

enum Alert : uint8_t { LOW_OXYGEN, NO_TEMP, HOT, COLD, LEVEL, LAYERS, BATTERY, NO_CLOCK, BAD_OXYGEN, ALERTS };
const char *const ALERT_TEXT[ALERTS] = {
    "Oxygen is low. Check the pump and watch the fish.",
    "No temperature reading. Check the probe cable.",
    "The water is very hot. Hot water holds less oxygen.",
    "The water is cold. Fish eat less, so feed less.",
    "The water level is low.",
    "The bottom is much colder than the top. Wind or heavy rain can mix the layers and drop the oxygen fast.",
    "The battery is low.",
    "The clock is not set, so the pump stays on. Set it from this page.",
    "The oxygen probe gives no sensible reading. The pump is back on night hours.",
};
// These wake somebody. The others only show on the page.
const bool ALERT_LOUD[ALERTS] = {true, true, true, false, true, false, true, false, true};
bool alertOn[ALERTS] = {};
uint8_t alertCount[ALERTS] = {};

uint32_t lastRead = 0, lastLog = 0, lastBeep = 0, lastWifiTry = 0;

uint32_t seconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

// ---- settings ----------------------------------------------------------------

String randomText(int n) {
  static const char set[] = "abcdefghjkmnpqrstuvwxyz23456789";  // no 0/o, 1/l/i
  String s;
  while ((int)s.length() < n) s += set[esp_random() % (sizeof(set) - 1)];
  return s;
}

void loadSettings() {
  prefs.begin("pond", false);
  cfg.key = prefs.getString("key", "");
  if (cfg.key.length() < 10) {
    cfg.key = randomText(10);
    prefs.putString("key", cfg.key);
  }
  rules.startMin = prefs.getInt("start", 22) * 60;
  rules.stopMin = prefs.getInt("stop", 8) * 60;
  cfg.hot = prefs.getFloat("hot", 38);
  cfg.cold = prefs.getFloat("cold", 18);
  cfg.oxygenFitted = prefs.getBool("oxygen", false);
  cfg.oxygenCalMv = prefs.getFloat("ocMv", 0);
  cfg.oxygenCalC = prefs.getFloat("ocC", 25);
  cfg.ssid = prefs.getString("ssid", "");
  cfg.pass = prefs.getString("pass", "");
  cfg.topic = prefs.getString("topic", "");
  cfg.topProbe = prefs.getULong64("top", 0);
}

// ---- sensors -----------------------------------------------------------------

uint64_t probeId(const DeviceAddress a) {
  uint64_t v = 0;
  for (int i = 0; i < 8; i++) v = v << 8 | a[i];
  return v;
}

void readTemperatures() {
  static bool waiting = false;
  if (waiting) {
    float t[2] = {NAN, NAN};
    uint64_t id[2] = {0, 0};
    DeviceAddress a;
    for (int i = 0; i < 2; i++) {
      if (!probes.getAddress(a, i)) continue;
      const float c = probes.getTempC(a);
      if (temperatureOk(c)) t[i] = c;
      id[i] = probeId(a);
    }
    // The first probe found counts as the top one until "top" is chosen over USB.
    const bool swap = cfg.topProbe && id[1] == cfg.topProbe;
    pond.top = t[swap ? 1 : 0];
    pond.deep = t[swap ? 0 : 1];
  }
  static uint8_t round = 0;
  if (++round % 6 == 0) probes.begin();  // finds a probe that was plugged in again
  probes.requestTemperatures();
  waiting = true;
}

float averageMv(int pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 32; i++) sum += analogReadMilliVolts(pin);
  return sum / 32.0f;
}

void readPond() {
  readTemperatures();
  pond.levelLow = digitalRead(PIN_LEVEL) == LOW;
  const float mv = averageMv(PIN_BATTERY);
  pond.battery = mv > 100 ? mv * BATTERY_RATIO / 1000.0f : NAN;
  pond.oxygen = pond.oxygenMv = NAN;
  if (cfg.oxygenFitted) {
    pond.oxygenMv = averageMv(PIN_OXYGEN);
    const float c = isnan(pond.deep) ? pond.top : pond.deep;
    if (cfg.oxygenCalMv > 100 && !isnan(c) && pond.oxygenMv > 20 && pond.oxygenMv < 3050) {
      const float o = oxygenFromMillivolts(pond.oxygenMv, c, cfg.oxygenCalMv, cfg.oxygenCalC);
      if (o >= 0 && o < 25) pond.oxygen = o;
    }
  }
}

// ---- alerts ------------------------------------------------------------------

void pushToPhone(const char *text) {
  if (cfg.topic.isEmpty() || WiFi.status() != WL_CONNECTED) return;
  const String url = "https://ntfy.sh/" + cfg.topic;
  esp_http_client_config_t c = {};
  c.url = url.c_str();
  c.method = HTTP_METHOD_POST;
  c.timeout_ms = 8000;
  c.crt_bundle_attach = esp_crt_bundle_attach;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  if (!h) return;
  esp_http_client_set_header(h, "Title", "Pond Watch");
  esp_http_client_set_post_field(h, text, strlen(text));
  const esp_err_t e = esp_http_client_perform(h);
  Serial.printf("phone alert: %s\n", esp_err_to_name(e));
  esp_http_client_cleanup(h);
}

// An alert has to hold for three readings (30 seconds) before it counts.
void setAlert(Alert a, bool now) {
  if (!now) {
    alertCount[a] = 0;
    alertOn[a] = false;
    return;
  }
  if (alertOn[a]) return;
  if (++alertCount[a] < 3) return;
  alertOn[a] = true;
  Serial.printf("ALERT: %s\n", ALERT_TEXT[a]);
  if (ALERT_LOUD[a]) pushToPhone(ALERT_TEXT[a]);
}

void checkAlerts(bool clockOk) {
  const float hottest = fmaxf(pond.top, pond.deep), coldest = fminf(pond.top, pond.deep);
  setAlert(LOW_OXYGEN, !isnan(pond.oxygen) && pond.oxygen < rules.oxygenOn);
  setAlert(BAD_OXYGEN, cfg.oxygenFitted && isnan(pond.oxygen));
  setAlert(NO_TEMP, isnan(pond.top) && isnan(pond.deep));
  setAlert(HOT, !isnan(hottest) && hottest > cfg.hot);
  setAlert(COLD, !isnan(coldest) && coldest < cfg.cold);
  setAlert(LEVEL, pond.levelLow);
  setAlert(LAYERS, !isnan(pond.top) && !isnan(pond.deep) && pond.top - pond.deep > 3.0f);
  setAlert(BATTERY, !isnan(pond.battery) && pond.battery > 6 && pond.battery < BATTERY_LOW_V);
  setAlert(NO_CLOCK, !clockOk);
}

void beep() {
  bool loud = false;
  for (int i = 0; i < ALERTS; i++) loud |= alertOn[i] && ALERT_LOUD[i];
  const uint32_t t = millis() - lastBeep;
  if (loud && t > 30000) lastBeep = millis();
  digitalWrite(PIN_BUZZER, loud && t < 900 && (t / 150) % 2 == 0);
}

// ---- log ---------------------------------------------------------------------

String num(float v, int digits) { return isnan(v) ? String() : String(v, (unsigned)digits); }

void trimLog() {
  // keep 60 days
  for (;;) {
    int count = 0;
    String oldest;
    File dir = LittleFS.open("/log");
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      const String n = f.name();
      count++;
      if (oldest.isEmpty() || n < oldest) oldest = n;
    }
    if (count <= 60) return;
    if (!LittleFS.remove("/log/" + oldest)) return;
  }
}

void writeLog(const struct tm &t) {
  char name[24], hm[8];
  strftime(name, sizeof name, "/log/%Y%m%d.csv", &t);
  strftime(hm, sizeof hm, "%H:%M", &t);
  const bool fresh = !LittleFS.exists(name);
  File f = LittleFS.open(name, "a", true);
  if (!f) return;
  if (fresh) f.println("time,top_c,bottom_c,oxygen_mg_l,level_low,battery_v,pump");
  f.printf("%s,%s,%s,%s,%d,%s,%d\n", hm, num(pond.top, 1).c_str(), num(pond.deep, 1).c_str(), num(pond.oxygen, 1).c_str(),
           pond.levelLow, num(pond.battery, 1).c_str(), aerator.on);
  f.close();
  if (fresh) trimLog();
}

// ---- phone page --------------------------------------------------------------

String quoted(const String &s) {
  String o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\';
    if ((uint8_t)c >= 0x20) o += c;
  }
  return o + "\"";
}

String orNull(float v, int d) { return isnan(v) ? String("null") : String(v, (unsigned)d); }

bool allowed() {
  if (server.header("X-Key") == cfg.key) return true;
  delay(400);  // slows down guessing
  server.send(403, "text/plain", "Wrong key. It is written on the box.");
  return false;
}

void sendNow() {
  struct tm t;
  String time;
  if (pondclock::read(t)) {
    char b[24];
    strftime(b, sizeof b, "%Y-%m-%d %H:%M", &t);
    time = b;
  }
  String j = "{\"top\":" + orNull(pond.top, 1) + ",\"deep\":" + orNull(pond.deep, 1) + ",\"oxygen\":" + orNull(pond.oxygen, 1) +
             ",\"fitted\":" + (cfg.oxygenFitted ? "true" : "false") + ",\"low\":" + (pond.levelLow ? "true" : "false") +
             ",\"battery\":" + orNull(pond.battery, 1) + ",\"time\":" + quoted(time) + ",\"pump\":" + (aerator.on ? "true" : "false") +
             ",\"why\":" + quoted(whyText(aerator.why)) + ",\"left\":" + aerator.manualLeft(seconds()) + ",\"alerts\":[";
  bool first = true;
  for (int i = 0; i < ALERTS; i++) {
    if (!alertOn[i]) continue;
    if (!first) j += ',';
    first = false;
    j += quoted(ALERT_TEXT[i]);
  }
  // Passwords and the alert address are never sent back to the page.
  j += "],\"set\":{\"start\":" + String(rules.startMin / 60) + ",\"stop\":" + String(rules.stopMin / 60) + ",\"hot\":" + String(cfg.hot, 0) +
       ",\"cold\":" + String(cfg.cold, 0) + ",\"oxygen\":" + (cfg.oxygenFitted ? "1" : "0") + ",\"ssid\":" + quoted(cfg.ssid) + "}}";
  server.send(200, "application/json", j);
}

void saveSettings() {
  if (!allowed()) return;
  const int start = server.arg("start").toInt(), stop = server.arg("stop").toInt();
  const float hot = server.arg("hot").toFloat(), cold = server.arg("cold").toFloat();
  if (start < 0 || start > 23 || stop < 0 || stop > 23 || hot < 20 || hot > 45 || cold < 0 || cold > 35 || cold >= hot)
    return server.send(400, "text/plain", "Not saved. Check the numbers.");
  rules.startMin = start * 60;
  rules.stopMin = stop * 60;
  cfg.hot = hot;
  cfg.cold = cold;
  cfg.oxygenFitted = server.arg("oxygen") == "1";
  prefs.putInt("start", start);
  prefs.putInt("stop", stop);
  prefs.putFloat("hot", hot);
  prefs.putFloat("cold", cold);
  prefs.putBool("oxygen", cfg.oxygenFitted);
  if (server.arg("topic").length()) {
    cfg.topic = "";
    for (char c : server.arg("topic")) if (isalnum((uint8_t)c) || c == '-' || c == '_') cfg.topic += c;
    prefs.putString("topic", cfg.topic);
  }
  const String ssid = server.arg("ssid");
  const bool wifiChanged = ssid != cfg.ssid || server.arg("pass").length();
  if (wifiChanged) {
    cfg.ssid = ssid;
    cfg.pass = server.arg("pass");
    prefs.putString("ssid", cfg.ssid);
    prefs.putString("pass", cfg.pass);
  }
  server.send(200, "text/plain", "Saved.");
  if (wifiChanged) {
    WiFi.disconnect();
    if (cfg.ssid.length()) WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  }
}

void saveClock() {
  if (!allowed()) return;
  const int y = server.arg("y").toInt(), mo = server.arg("mo").toInt(), d = server.arg("d").toInt();
  const int h = server.arg("h").toInt(), mi = server.arg("mi").toInt(), s = server.arg("s").toInt();
  const bool sane = y >= 2025 && y < 2100 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h >= 0 && h < 24 && mi >= 0 && mi < 60 && s >= 0 && s < 60;
  if (!sane) return server.send(400, "text/plain", "That is not a time.");
  if (!pondclock::write(y, mo, d, h, mi, s)) return server.send(500, "text/plain", "The clock module does not answer. Check its four wires.");
  server.send(200, "text/plain", "Clock set.");
}

void setPump() {
  if (!allowed()) return;
  const String m = server.arg("mode");
  aerator.byHand(m == "on" ? Manual::On : m == "off" ? Manual::Off : Manual::Auto, seconds());
  controlPump();
  server.send(200, "text/plain", "Done.");
}

void sendLog() {
  String day = server.arg("day");
  if (day.isEmpty()) {
    struct tm t;
    if (!pondclock::read(t)) return server.send(200, "text/csv", "");
    char b[12];
    strftime(b, sizeof b, "%Y%m%d", &t);
    day = b;
  }
  for (char c : day) if (!isdigit((uint8_t)c)) return server.send(400, "text/plain", "Bad day");
  File f = LittleFS.open("/log/" + day + ".csv");
  if (!f) return server.send(200, "text/csv", "");
  server.streamFile(f, "text/csv");
}

void sendDays() {
  String names[64];
  int n = 0;
  File dir = LittleFS.open("/log");
  for (File f = dir.openNextFile(); f && n < 64; f = dir.openNextFile()) names[n++] = String(f.name()).substring(0, 8);
  std::sort(names, names + n);
  String j = "[";
  for (int i = 0; i < n; i++) j += (i ? ",\"" : "\"") + names[i] + "\"";
  server.send(200, "application/json", j + "]");
}

// ---- pump --------------------------------------------------------------------

void controlPump() {
  struct tm t;
  PondInput in;
  in.clockOk = pondclock::read(t);
  if (in.clockOk) in.minute = t.tm_hour * 60 + t.tm_min;
  in.oxygenFitted = cfg.oxygenFitted;
  in.oxygenOk = !isnan(pond.oxygen);
  in.oxygen = pond.oxygen;
  const bool before = aerator.on;
  aerator.update(seconds(), in, rules);
  digitalWrite(PIN_RELAY, aerator.on ? !RELAY_ACTIVE : RELAY_ACTIVE);  // relay off = pump on
  digitalWrite(PIN_LED, aerator.on);
  if (before != aerator.on) Serial.printf("pump %s: %s\n", aerator.on ? "on" : "off", whyText(aerator.why));
  checkAlerts(in.clockOk);
  if (in.clockOk && (lastLog == 0 || millis() - lastLog >= 600000)) {
    lastLog = millis();
    writeLog(t);
  }
}

// ---- USB commands: status, top, oxygen ----------------------------------------

void usbCommand(String s) {
  s.trim();
  if (s == "status") {
    Serial.printf("wifi PondWatch, key %s\ntop %.1f C, bottom %.1f C, oxygen %.1f mg/L (%.0f mV), level %s, battery %.1f V, pump %s\n",
                  cfg.key.c_str(), pond.top, pond.deep, pond.oxygen, pond.oxygenMv, pond.levelLow ? "low" : "ok", pond.battery, aerator.on ? "on" : "off");
  } else if (s == "top") {
    // Warm one probe in your hand, then send "top": the warmer one becomes the top probe.
    DeviceAddress a, b;
    if (!probes.getAddress(a, 0) || !probes.getAddress(b, 1)) return (void)Serial.println("I need two probes for this.");
    cfg.topProbe = probeId(probes.getTempC(a) >= probes.getTempC(b) ? a : b);
    prefs.putULong64("top", cfg.topProbe);
    Serial.println("Saved. The warmer probe is now the top one.");
  } else if (s == "oxygen") {
    // Probe in water that has been stirred with air for 20 minutes.
    const float c = isnan(pond.deep) ? pond.top : pond.deep, mv = averageMv(PIN_OXYGEN);
    if (isnan(c) || mv < 200) return (void)Serial.println("Not saved. I need a temperature and at least 200 mV from the oxygen board.");
    cfg.oxygenCalMv = mv;
    cfg.oxygenCalC = c;
    prefs.putFloat("ocMv", mv);
    prefs.putFloat("ocC", c);
    Serial.printf("Saved: %.0f mV at %.1f C counts as full.\n", mv, c);
  } else if (s.length()) {
    Serial.println("Commands: status, top, oxygen");
  }
}

void setup() {
  // Pump first: everything below may fail and the pump still runs.
  digitalWrite(PIN_RELAY, !RELAY_ACTIVE);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LEVEL, INPUT_PULLUP);

  Serial.begin(115200);
  loadSettings();
  Wire.begin(PIN_SDA, PIN_SCL);
  probes.begin();
  probes.setWaitForConversion(false);
  if (!LittleFS.begin(true)) Serial.println("No storage: the log is off.");
  LittleFS.mkdir("/log");

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("PondWatch", cfg.key.c_str());
  if (cfg.ssid.length()) WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  Serial.printf("\nPond Watch\nJoin Wi-Fi \"PondWatch\" with key %s, then open http://192.168.4.1\nWrite the key on the box.\n", cfg.key.c_str());

  static const char *headers[] = {"X-Key"};
  server.collectHeaders(headers, 1);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/now", HTTP_GET, sendNow);
  server.on("/api/log", HTTP_GET, sendLog);
  server.on("/api/days", HTTP_GET, sendDays);
  server.on("/api/pump", HTTP_POST, setPump);
  server.on("/api/clock", HTTP_POST, saveClock);
  server.on("/api/settings", HTTP_POST, saveSettings);
  server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
  server.begin();

  // If the program hangs for 40 seconds the board restarts, and the pump runs meanwhile.
  esp_task_wdt_config_t w = {.timeout_ms = 40000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&w) != ESP_OK) esp_task_wdt_init(&w);
  esp_task_wdt_add(nullptr);
}

void loop() {
  esp_task_wdt_reset();
  server.handleClient();
  beep();
  if (millis() - lastRead >= 10000 || lastRead == 0) {
    lastRead = millis();
    readPond();
    controlPump();
  }
  if (cfg.ssid.length() && WiFi.status() != WL_CONNECTED && millis() - lastWifiTry > 60000) {
    lastWifiTry = millis();
    WiFi.reconnect();
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(2);
}
