// Site Watch: an ESP32 that tries your web addresses every minute and writes down when one is down.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// It first makes sure its own internet works. Only then does a silent address count against the
// address. Addresses are added on its page, with a key that the board shows over USB.
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_timer.h>
#include <time.h>

#include "config.h"
#include "site_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
sites::List list;
downlog::Log outages;
downlog::Track track[sites::MAX_SITES];
int lastCode[sites::MAX_SITES];        // the last answer: 200 is fine, below 0 means no answer at all
uint32_t lastMs[sites::MAX_SITES];     // how long that answer took
bool offline = false;                  // the board itself has no internet right now
bool clockKnown = false;
String wifiName, key;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static uint32_t timeNow() {
  const uint32_t t = (uint32_t)time(nullptr);
  return t >= downlog::REAL_TIME ? t : 0;
}

void saveOutages() {
  if (outages.count) prefs.putBytes("list", outages.list, outages.bytes());
  else prefs.remove("list");
}
void saveSites() {
  static char text[sites::MAX_SITES * (sites::MAX_NAME + sites::MAX_URL + 2) + 1];
  list.write(text, sizeof text);
  prefs.putString("sites", text);
}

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

// Asks for the address and gives back the answer's number. The page itself is not read.
// For https the board does not check who it is talking to: it only wants to know that someone answers.
int ask(const char *url, uint32_t &ms) {
  const uint32_t t0 = millis();
  HTTPClient http;
  http.setConnectTimeout(ANSWER_WITHIN);
  http.setTimeout(ANSWER_WITHIN);
  int code = -1;
  if (!strncmp(url, "https://", 8)) {
    WiFiClientSecure c;
    c.setInsecure();
    if (http.begin(c, url)) code = http.GET();
    http.end();
  } else {
    WiFiClient c;
    if (http.begin(c, url)) code = http.GET();
    http.end();
  }
  ms = millis() - t0;
  return code;
}

void checkOne(int i) {
  const int code = ask(list.site[i].url, lastMs[i]);
  lastCode[i] = code;
  downlog::Ended e;
  if (track[i].check(sites::goodAnswer(code), upSeconds(), (uint32_t)i, e)) {
    if (outages.ended(e, upSeconds(), timeNow())) saveOutages();
    Serial.printf("%s is back after %lu minutes.\n", list.site[i].name, (unsigned long)((e.toUp - e.fromUp) / 60));
  }
}

String stateJson() {
  String s;
  s.reserve(256 + list.count * 220 + outages.count * 30);
  s += "{\"now\":";
  s += timeNow();
  s += ",\"every\":";
  s += CHECK_EVERY;
  s += ",\"offline\":";
  s += offline ? "true" : "false";
  s += ",\"sites\":[";
  for (int i = 0; i < list.count; i++) {
    if (i) s += ',';
    s += "{\"name\":\"";
    s += list.site[i].name;
    s += "\",\"url\":\"";
    s += list.site[i].url;
    s += "\",\"down\":";
    s += track[i].downFor(upSeconds());
    s += ",\"code\":";
    s += lastCode[i];
    s += ",\"ms\":";
    s += lastMs[i];
    s += '}';
  }
  s += "],\"list\":[";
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://sitewatch.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key for changes: %s\naddresses: %d\noutages written down: %d\n", key.c_str(), list.count, outages.count);
    for (int i = 0; i < list.count; i++) Serial.printf("  %s  %s  last answer %d\n", list.site[i].name, list.site[i].url, lastCode[i]);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "clear") {
    outages.count = 0;
    saveOutages();
    Serial.println("The list of outages is empty now.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | clear | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("sitewatch", false);
  static uint8_t kept[sizeof(downlog::Outage) * downlog::MAX_OUTAGES];
  outages.load(kept, prefs.getBytes("list", kept, sizeof kept));
  list.read(prefs.getString("sites", "").c_str());
  key = prefs.getString("key", "");
  if (key.length() != 6) {                      // made once, on the first start
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  for (int i = 0; i < sites::MAX_SITES; i++) lastCode[i] = 0;

  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("sitewatch");
  if (wifiName.length()) {
    WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
    configTime(0, 0, "pool.ntp.org", "time.google.com");
  }
  if (MDNS.begin("sitewatch")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/add", HTTP_POST, [] {
    if (!keyOk()) return;
    if (!list.add(server.arg("name").c_str(), server.arg("url").c_str()))
      return server.send(400, "text/plain", list.count == sites::MAX_SITES ? "The list is full: six addresses." : "Give a short name, and an address that starts with http:// or https://");
    track[list.count - 1] = downlog::Track();
    lastCode[list.count - 1] = 0;
    saveSites();
    server.send(200, "text/plain", "Added. It is tried within a minute.");
  });
  server.on("/api/remove", HTTP_POST, [] {
    if (!keyOk()) return;
    const int i = server.arg("i").toInt();
    if (!list.remove(i)) return server.send(400, "text/plain", "No such address.");
    for (int k = i; k < sites::MAX_SITES - 1; k++) { track[k] = track[k + 1]; lastCode[k] = lastCode[k + 1]; lastMs[k] = lastMs[k + 1]; }
    sites::forget(outages, (uint32_t)i);
    saveSites();
    saveOutages();
    server.send(200, "text/plain", "Removed.");
  });
  server.begin();
  Serial.printf("\nSite Watch. %d addresses, %d outages written down.\nSend \"status\" to see more.\n", list.count, outages.count);
}

void loop() {
  server.handleClient();

  static uint32_t lastTick = 0, lastRound = 0, lastJoin = 0;
  static int next = -1;                         // the address to try next in this round, or -1 between rounds
  const uint32_t up = upSeconds();
  const bool wifi = WiFi.status() == WL_CONNECTED;
  if (up != lastTick) {                          // once a second
    lastTick = up;
    if (!clockKnown && timeNow()) {
      clockKnown = true;
      if (outages.clockKnown(up, timeNow())) saveOutages();
    }
    if (next < 0 && wifi && list.count && (lastRound == 0 || up - lastRound >= CHECK_EVERY)) {
      lastRound = up ? up : 1;
      offline = !internetWorks();                // no internet here: nobody is blamed in this round
      if (!offline) next = 0;
    }
    bool anyDown = false;
    for (int i = 0; i < list.count; i++) anyDown |= track[i].down;
    digitalWrite(PIN_LED, anyDown || ((!wifi || offline) && (up & 1)));   // steady: an address is down. Blinking: no internet here
    if (wifiName.length() && !wifi && millis() - lastJoin > 30000) {
      lastJoin = millis();
      WiFi.reconnect();
    }
  }
  if (next >= 0) {                               // one address per turn, so the page stays quick
    if (next < list.count) checkOne(next);
    next = next + 1 < list.count ? next + 1 : -1;
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
