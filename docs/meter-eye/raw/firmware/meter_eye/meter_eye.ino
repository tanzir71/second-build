// Meter Eye: an ESP32 with a small light sensor taped over the blinking light of your electricity meter.
// It counts the blinks. That gives the units you used, hour by hour, and the power your home draws right now.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// The rules are in meter_logic.h, with no Arduino in them, and are checked on a computer.
// NOT YET RUN ON A REAL BOARD OR A REAL METER.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#include <time.h>

#include "config.h"
#include "meter_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
metereye::Eye eye;                               // the interrupt writes in it: use look() to read it
metereye::Book book;
portMUX_TYPE eyeLock = portMUX_INITIALIZER_UNLOCKED;
String wifiName, key;
uint32_t taken = 0;                              // blinks of `eye` that are in the book already
uint32_t savedTotal = 0, savedHour = 0, flashUntil = 0;
bool watching = false, saveSoon = false;

static bool seesLight() { return digitalRead(PIN_SENSOR) == (LIGHT_IS_LOW ? LOW : HIGH); }

// Runs on every change of the sensor. It only notes the change and its time.
void IRAM_ATTR onChange() {
  const uint32_t us = micros();
  portENTER_CRITICAL_ISR(&eyeLock);
  eye.edge(seesLight(), us);
  portEXIT_CRITICAL_ISR(&eyeLock);
}

// A copy of the blink counter, taken while the interrupt is held off.
metereye::Eye look() {
  portENTER_CRITICAL(&eyeLock);
  eye.idle(micros());
  const metereye::Eye copy = eye;
  portEXIT_CRITICAL(&eyeLock);
  return copy;
}

static uint32_t timeNow() {
  const uint32_t t = (uint32_t)time(nullptr);
  return t >= 1700000000 ? t : 0;
}
static uint32_t localNow() {
  const uint32_t t = timeNow();
  return t ? t + (uint32_t)((int32_t)UTC_OFFSET_MINUTES * 60) : 0;
}

// The whole book is written once an hour and after a change on the page. The total alone is written once a
// minute, so a power cut loses a minute of counting at most, and the flash is not worn out.
void saveBook() {
  prefs.putBytes("book", &book, sizeof book);
  prefs.putUInt("total", book.total);
  savedTotal = book.total;
  savedHour = book.hourAt;
  saveSoon = false;
}

void loadBook() {
  metereye::Book b;
  if (prefs.getBytesLength("book") == sizeof b && prefs.getBytes("book", &b, sizeof b) == sizeof b && b.sound()) book = b;
  else book.imp = BLINKS_FOR_A_UNIT;
  const uint32_t t = prefs.getUInt("total", 0);
  if (t > book.total && t - book.total < 200000) book.add(t - book.total);     // the minutes before the power went
  savedTotal = book.total;
  savedHour = book.hourAt;
}

void setMeter(uint32_t imp) {
  book.imp = imp;
  portENTER_CRITICAL(&eyeLock);
  eye.minGap = metereye::minGapUs(imp);
  portEXIT_CRITICAL(&eyeLock);
}

// Open to everyone on your Wi-Fi. The counts are blinks: the page divides them by `imp` to get units.
String stateJson() {
  const metereye::Eye e = look();
  const uint32_t us = micros();
  String s;
  s.reserve(1500);
  s += "{\"up\":";
  s += (uint32_t)(millis() / 1000);
  s += ",\"now\":";
  s += timeNow();
  s += ",\"local\":";
  s += localNow();
  s += ",\"imp\":";
  s += book.imp;
  s += ",\"watts\":";
  s += e.watts(book.imp, us);
  s += ",\"ago\":";
  s += e.ago(us);
  s += ",\"blinks\":";
  s += e.blinks;
  s += ",\"thrown\":";
  s += e.thrown;
  s += ",\"stuck\":";
  s += e.stuck ? "true" : "false";
  s += ",\"total\":";
  s += book.total;
  s += ",\"began\":";
  s += book.began;
  s += ",\"today\":";
  s += book.today();
  s += ",\"monthAt\":";
  s += book.monthAt;
  s += ",\"hours\":[";
  for (int i = metereye::HOURS - 1; i >= 0; i--) { s += book.hourBack(i); if (i) s += ','; }
  s += "],\"days\":[";
  for (int i = 30; i >= 0; i--) { s += book.dayBack(i); if (i) s += ','; }
  s += "],\"months\":[";
  for (int i = 11; i >= 0; i--) { s += book.monthBack(i); if (i) s += ','; }
  s += "],\"price\":";
  s += book.price;
  s += ",\"warn\":";
  s += book.warn;
  s += ",\"has\":";
  s += book.hasBalance ? "true" : "false";
  s += ",\"left\":";
  s += book.left();
  s += ",\"days10\":";
  s += book.daysLeft10();
  s += ",\"low\":";
  s += book.low() ? "true" : "false";
  s += ",\"perDay\":";
  s += book.perDay();
  s += ",\"when\":";
  s += book.balanceWhen;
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
    const metereye::Eye e = look();
    const uint32_t us = micros();
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. Send \"wifi\" to set it.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://metereye.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key for changes: %s\n", key.c_str());
    Serial.printf("meter: %lu blinks for one unit\n", (unsigned long)book.imp);
    Serial.printf("sensor: sees %s now. %lu blinks counted since the start, %lu thrown away\n", seesLight() ? "LIGHT" : "dark", (unsigned long)e.blinks, (unsigned long)e.thrown);
    if (e.stuck) Serial.println("The sensor sees light all the time. Turn its screw, and keep other light away from it.");
    if (e.ago(us) >= 0) Serial.printf("last blink: %ld seconds ago\n", (long)e.ago(us));
    const int32_t w = e.watts(book.imp, us);
    if (w >= 0) Serial.printf("now: %ld W\n", (long)w);
    Serial.printf("clock: %s. total: %lu blinks\n", timeNow() ? "known" : "not known yet", (unsigned long)book.total);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    saveBook();
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "watch") {
    watching = !watching;
    Serial.println(watching ? "Watching: one line for every blink. Send \"watch\" again to stop." : "Not watching.");
  } else if (c == "restart") {
    saveBook();
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | watch | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_SENSOR, LIGHT_IS_LOW ? INPUT_PULLUP : INPUT_PULLDOWN);     // with no sensor on the pin it reads dark
  Serial.begin(115200);
  prefs.begin("metereye", false);
  key = prefs.getString("key", "");
  if (key.length() != 6) {                       // made once, on the first start
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  loadBook();
  eye.minGap = metereye::minGapUs(book.imp);
  eye.start(seesLight(), micros());
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR), onChange, CHANGE);

  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("metereye");
  if (wifiName.length()) {
    WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
    configTime(0, 0, "pool.ntp.org", "time.google.com");
  }
  if (MDNS.begin("metereye")) MDNS.addService("http", "tcp", 80);

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/set", HTTP_POST, [] {
    if (!keyOk()) return;
    const long imp = server.arg("imp").toInt();
    String p = server.arg("price"), w = server.arg("warn");
    p.trim();
    w.trim();
    const int32_t price = p.length() ? metereye::toHundredths(p.c_str()) : 0, warn = w.length() ? metereye::toHundredths(w.c_str()) : 0;
    if (imp < (long)metereye::IMP_MIN || imp > (long)metereye::IMP_MAX) return server.send(400, "text/plain", "The number of the meter is between 100 and 20000. It is printed next to the blinking light.");
    if (price < 0 || price > 100000 || warn < 0) return server.send(400, "text/plain", "Type amounts like 8.50");
    setMeter((uint32_t)imp);
    book.price = (uint32_t)price;
    book.warn = (uint32_t)warn;
    saveBook();
    server.send(200, "text/plain", "Saved.");
  });
  server.on("/api/balance", HTTP_POST, [] {
    if (!keyOk()) return;
    String t = server.arg("taka");
    t.trim();
    if (!t.length()) {
      book.hasBalance = 0;
      saveBook();
      return server.send(200, "text/plain", "The balance is forgotten.");
    }
    const int32_t b = metereye::toHundredths(t.c_str());
    if (b < 0) return server.send(400, "text/plain", "Type the amount the meter shows, like 412.50");
    book.setBalance(b, timeNow());
    saveBook();
    server.send(200, "text/plain", book.price ? "Saved. It counts down from here." : "Saved. Set the price of a unit too, or it cannot count down.");
  });
  server.on("/api/clear", HTTP_POST, [] {
    if (!keyOk()) return;
    book.clear();
    saveBook();
    server.send(200, "text/plain", "The count starts again from zero. The settings are kept.");
  });
  server.begin();
  Serial.printf("\nMeter Eye. %lu blinks for one unit. Send \"status\" to see more.\n", (unsigned long)book.imp);
}

void loop() {
  server.handleClient();

  const metereye::Eye e = look();
  if (e.blinks != taken) {                       // new blinks: into the book at once
    const uint32_t n = e.blinks - taken, local = localNow();
    taken = e.blinks;
    if (local) book.roll(local);
    if (!book.began) book.began = timeNow();
    book.add(n);
    flashUntil = millis() + 60;
    if (watching) {
      const int32_t w = e.watts(book.imp, e.lastUs);
      if (w >= 0) Serial.printf("blink. %lu ms after the one before: %ld W\n", (unsigned long)(e.gapUs / 1000), (long)w);
      else Serial.println("blink. The first one.");
    }
  }
  // The small light: a short flash for every blink that was counted. With little money left it is on, and goes
  // dark for the flash. It flickers fast while the sensor sees light all the time.
  const bool flash = (int32_t)(flashUntil - millis()) > 0;
  digitalWrite(PIN_LED, e.stuck ? (millis() / 100) & 1 : book.low() ? !flash : flash);

  static uint32_t lastTick = 0, lastMinute = 0, lastJoin = 0;
  const uint32_t up = millis() / 1000;
  if (up != lastTick) {                          // once a second
    lastTick = up;
    const uint32_t local = localNow();
    if (local) book.roll(local);                 // the hour moves on, blinks or not
    if (book.hourAt != savedHour || saveSoon) saveBook();
    else if (up - lastMinute >= 60) {
      lastMinute = up;
      if (book.total != savedTotal) {
        prefs.putUInt("total", book.total);
        savedTotal = book.total;
      }
    }
    if (wifiName.length() && WiFi.status() != WL_CONNECTED && millis() - lastJoin > 30000) {
      lastJoin = millis();
      WiFi.reconnect();
    }
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(2);
}
