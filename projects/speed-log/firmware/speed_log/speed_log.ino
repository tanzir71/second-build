// Speed Log: an ESP32 on your home Wi-Fi that measures the download speed through the day.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// Every 30 minutes it downloads up to one megabyte of a test file, on four connections at once,
// and writes down how fast it came. Its page shows the last week: when the line is slow, and
// when a test failed.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <time.h>

#include "config.h"
#include "speed_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
speedlog::Log tests;
speedlog::Plan plan;
bool joinedOnce = false;     // nothing is written down before the first time the Wi-Fi works
bool clockKnown = false;
String wifiName;
uint32_t usedKB = 0;         // what the tests have downloaded since the board was switched on

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static uint32_t timeNow() {
  const uint32_t t = (uint32_t)time(nullptr);
  return t >= speedlog::REAL_TIME ? t : 0;
}

void saveList() {
  if (tests.count) prefs.putBytes("list", tests.list, tests.bytes());
  else prefs.remove("list");
}

static const char *why(uint8_t what) {
  switch (what) {
    case speedlog::NO_WIFI: return "no Wi-Fi";
    case speedlog::NO_ANSWER: return "the test server did not answer";
    case speedlog::NOT_A_FILE: return "the test server sent something that is not the file";
    default: return "it stopped in the middle, or it was too little to measure";
  }
}

// One test. It takes ten seconds at the most, and a little more when the server does not answer.
speedlog::Test runTest() {
  using namespace speedlog;
  Test bad = {0, 0, 255, NO_ANSWER};
  if (WiFi.status() != WL_CONNECTED) { bad.what = NO_WIFI; return bad; }
  IPAddress ip;
  if (!WiFi.hostByName(TEST_HOST, ip)) return bad;

  static WiFiClient line[MAX_STREAMS];
  const int n = plan.streams;
  uint32_t knock = 255;                         // the shortest time the server took to answer a knock
  bool all = true;
  for (int i = 0; i < n && all; i++) {
    const int64_t t = esp_timer_get_time();
    all = line[i].connect(ip, TEST_PORT, 3000);
    const uint32_t ms = (uint32_t)((esp_timer_get_time() - t + 500) / 1000);
    if (all && ms < knock) knock = ms;
    if (all) line[i].setNoDelay(true);
  }
  if (!all) {
    for (int i = 0; i < n; i++) line[i].stop();
    return bad;
  }
  bad.ms = (uint8_t)knock;

  String path = TEST_PATH;
  if (path.endsWith("=")) path += plan.each();
  for (int i = 0; i < n; i++)                   // ask on all of them first, then read
    line[i].printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: speed-log\r\nAccept: */*\r\nRange: bytes=0-%lu\r\nConnection: close\r\n\r\n",
                   path.c_str(), TEST_HOST, (unsigned long)(plan.each() - 1));

  static uint8_t buf[1460];
  Head head[MAX_STREAMS];
  Meter meter;
  bool notFile = false;
  meter.begin(n, millis());
  while (!notFile && !meter.done(millis())) {
    bool any = false;
    for (int i = 0; i < n && !notFile; i++) {
      const int have = line[i].available();
      if (have > 0) {
        any = true;
        const int got = line[i].read(buf, have > (int)sizeof buf ? (int)sizeof buf : have);
        if (got <= 0) continue;
        const uint32_t now = millis();
        const int inHead = head[i].feed(buf, got);
        if (head[i].hopeless()) notFile = true;
        else if (got > inHead) meter.got(i, (uint32_t)(got - inHead), now);
        if (meter.of(i) >= plan.each()) meter.end(i);
      } else if (!line[i].connected()) {
        meter.end(i);
      }
    }
    if (!any) delay(1);
  }
  const uint32_t now = millis();
  for (int i = 0; i < n; i++) line[i].stop();
  usedKB += (meter.all() + 999) / 1000;
  if (notFile) { bad.what = NOT_A_FILE; return bad; }
  return meter.result((uint8_t)knock, now);
}

void doTest() {
  digitalWrite(PIN_LED, HIGH);
  const speedlog::Test t = runTest();
  digitalWrite(PIN_LED, LOW);
  if (!clockKnown && timeNow()) {
    clockKnown = true;
    tests.clockKnown(upSeconds(), timeNow());
  }
  tests.add(t, upSeconds(), timeNow());
  saveList();
  if (t.what == speedlog::GOOD) Serial.printf("Test: %.1f Mbit/s. The server answered in %u ms.\n", t.speed / 100.0, t.ms);
  else Serial.printf("Test failed: %s.\n", why(t.what));
}

String stateJson() {
  const uint16_t usual = tests.usual();
  const uint32_t now = timeNow();
  const speedlog::Summary day = tests.since(now ? now - 86400 : 0, SLOW_BELOW);
  int lastGood = -1;
  for (int i = tests.count - 1; i >= 0 && lastGood < 0; i--) if (tests.list[i].what == speedlog::GOOD) lastGood = i;
  String s;
  s.reserve(512 + tests.count * 28);
  s += "{\"now\":";       s += now;
  s += ",\"up\":";        s += upSeconds();
  s += ",\"every\":";     s += plan.every;
  s += ",\"bytes\":";     s += plan.bytes;
  s += ",\"streams\":";   s += plan.streams;
  s += ",\"aday\":";      s += plan.aDay();
  s += ",\"slow\":";      s += SLOW_BELOW;
  s += ",\"server\":\"" TEST_HOST "\"";
  s += ",\"next\":";      s += plan.wait(upSeconds());
  s += ",\"used\":";      s += usedKB;
  s += ",\"usual\":";     s += usual;
  s += ",\"limit\":";     s += lastGood < 0 ? 0 : speedlog::limit(tests.list[lastGood].ms, plan.streams);
  s += ",\"day\":[";      s += day.tests;
  s += ',';               s += day.good;
  s += ',';               s += day.failed;
  s += ',';               s += day.slow;
  s += ',';               s += day.best;
  s += ',';               s += day.worst;
  s += ',';               s += day.middle;
  s += "],\"tests\":[";
  for (int i = 0; i < tests.count; i++) {
    const speedlog::Test &t = tests.list[i];
    if (i) s += ',';
    s += '[';  s += t.at;
    s += ',';  s += t.speed;
    s += ',';  s += t.ms;
    s += ',';  s += t.what;
    s += ',';  s += (int)speedlog::mark(t, usual, SLOW_BELOW, plan.streams);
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://speedlog.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("clock: %s\ntests written down: %d\n", clockKnown ? "set" : "not set yet", tests.count);
    if (tests.count) {
      const speedlog::Test &t = tests.list[tests.count - 1];
      if (t.what == speedlog::GOOD) Serial.printf("last test: %.1f Mbit/s, the server answered in %u ms\n", t.speed / 100.0, t.ms);
      else Serial.printf("last test: failed, %s\n", why(t.what));
    }
    Serial.printf("next test: in %lu minutes\n", (unsigned long)((plan.wait(upSeconds()) + 59) / 60));
    Serial.printf("one test: up to %lu kB from %s, on %d connections. At the most %lu MB a day.\n", (unsigned long)(plan.bytes / 1000), TEST_HOST, plan.streams, (unsigned long)(plan.aDay() / 1000));
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "test") {
    if (WiFi.status() != WL_CONNECTED) Serial.println("No Wi-Fi. Send \"status\".");
    else { Serial.println("Testing. This takes up to ten seconds."); joinedOnce = true; plan.soon(upSeconds()); }
  } else if (c == "clear") {
    tests.count = 0;
    saveList();
    Serial.println("The list is empty now.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | test | clear | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("speedlog", false);
  static uint8_t kept[sizeof(speedlog::Test) * speedlog::MAX_TESTS];
  tests.load(kept, prefs.getBytes("list", kept, sizeof kept));
  plan.every = (uint32_t)TEST_EVERY_MINUTES * 60;
  plan.bytes = TEST_BYTES;
  plan.streams = CONNECTIONS;
  plan.fix();

  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("speedlog");
  if (wifiName.length()) {
    WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
    configTime(0, 0, "pool.ntp.org", "time.google.com");   // world time. The page shows it in your own time
  }
  if (MDNS.begin("speedlog")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.begin();
  Serial.printf("\nSpeed Log. %d tests written down.\nSend \"status\" to see more.\n", tests.count);
}

void loop() {
  server.handleClient();

  static uint32_t lastTick = 0, lastJoin = 0;
  const uint32_t up = upSeconds();
  if (up != lastTick) {            // once a second
    lastTick = up;
    const bool wifi = WiFi.status() == WL_CONNECTED;
    if (wifi) joinedOnce = true;
    if (!clockKnown && timeNow()) {
      clockKnown = true;
      if (tests.clockKnown(up, timeNow())) saveList();
    }
    if (plan.due(up, joinedOnce)) doTest();
    // on: a test is running. Slow blink: no Wi-Fi name yet, or the Wi-Fi never answered.
    digitalWrite(PIN_LED, !joinedOnce && (up & 1));
    if (wifiName.length() && !wifi && millis() - lastJoin > 30000) {
      lastJoin = millis();
      WiFi.reconnect();
    }
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
