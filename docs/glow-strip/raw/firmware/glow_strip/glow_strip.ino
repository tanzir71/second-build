// Glow Strip: a strip of colour lights (WS2812B) that you set from your phone. No app, no cloud.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// An ESP32 and a light strip on three push-on wires. Colour, brightness, four looks, a sleep timer
// and a wake-up light, on a page at glowstrip.local. The rules are in glow_logic.h.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "glow_logic.h"
#include "page.h"

#define CORE3 (ESP_ARDUINO_VERSION_MAJOR >= 3)   // the esp32 core changed a few names in version 3
#define BOOT_BUTTON 0

Preferences prefs;
WebServer server(80);
glow::Look look;
glow::Wake wake;
String wifiName, key;
long zoneMinutes = 360;
int lights = LED_COUNT;
uint64_t sleepUntil = 0, saveAt = 0;
bool waking = false, wakeDismissed = false, wireOk = false;
int keptPercent = 100;
uint32_t milliampsNow = 0;

static uint8_t pixels[glow::LEDS_MOST * 3], sent[glow::LEDS_MOST * 3];
static rmt_data_t onWire[glow::LEDS_MOST * 24];
#if !CORE3
rmt_obj_t *wire = nullptr;
#endif

static uint64_t nowMs() { return (uint64_t)(esp_timer_get_time() / 1000); }
static bool clockSet() { return time(nullptr) > 1600000000; }       // before that the clock still stands at 1970

// ---------------------------------------------------------------- the wire to the strip
bool startWire() {
#if CORE3
  return rmtInit(PIN_DATA, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 40000000);      // one tick is 25 billionths of a second
#else
  wire = rmtInit(PIN_DATA, true, RMT_MEM_64);
  if (!wire) return false;
  rmtSetTick(wire, 25);
  return true;
#endif
}

void show() {
  size_t n = 0;
  glow::Pulse one[24];
  for (int i = 0; i < lights; i++) {
    glow::pulses(pixels + i * 3, 1, one);
    for (const glow::Pulse &p : one) {
      onWire[n].level0 = 1; onWire[n].duration0 = p.high;
      onWire[n].level1 = 0; onWire[n].duration1 = p.low;
      n++;
    }
  }
  memcpy(sent, pixels, sizeof sent);
  if (!wireOk) return;
#if CORE3
  rmtWrite(PIN_DATA, onWire, n, 200);
#else
  rmtWriteBlocking(wire, onWire, n);
#endif
}

// Works out what every light shows now, keeps the power under the limit, and sends it.
void draw() {
  const uint64_t now = nowMs();
  if (sleepUntil && now >= sleepUntil) { look.on = 0; sleepUntil = 0; saveAt = now + 1000; }
  const int level = clockSet() ? glow::wakeLevel(wake, glow::weekSecond(time(nullptr), zoneMinutes)) : -1;
  if (level < 0) wakeDismissed = false;                // the morning is over: the next one may come
  waking = level >= 0 && !wakeDismissed;
  if (waking) glow::renderWake(level, lights, pixels);
  else glow::render(look, now, lights, pixels, glow::sleepFactor(now, sleepUntil));
  keptPercent = glow::limit(pixels, lights, POWER_LIMIT_MA);
  milliampsNow = glow::milliamps(pixels, lights);
  // A steady light is sent again only once a second. Every sending is a small chance of a flicker while Wi-Fi is busy.
  static uint64_t again = 0;
  if (now < again && !memcmp(sent, pixels, (size_t)lights * 3)) return;
  again = now + 1000;
  show();
}

void saveSoon() { saveAt = nowMs() + 5000; }           // not at once: a finger on the slider sends many changes

String clockText() {
  static const char *DAYS[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  if (!clockSet()) return "not set";
  const uint32_t w = glow::weekSecond(time(nullptr), zoneMinutes);
  char t[16];
  snprintf(t, sizeof t, "%s %02lu:%02lu", DAYS[w / 86400], (unsigned long)(w % 86400 / 3600), (unsigned long)(w % 3600 / 60));
  return t;
}

String stateJson() {
  char colour[8], at[8];
  snprintf(colour, sizeof colour, "%02x%02x%02x", look.r, look.g, look.b);
  snprintf(at, sizeof at, "%02d:%02d", wake.minute / 60, wake.minute % 60);
  const uint64_t now = nowMs();
  return String("{\"on\":") + look.on + ",\"mode\":" + look.mode + ",\"colour\":\"" + colour + "\",\"bright\":" + look.bright + ",\"lights\":" + lights +
         ",\"sleep\":" + String(sleepUntil > now ? (uint32_t)((sleepUntil - now + 999) / 1000) : 0) + ",\"waking\":" + (waking ? 1 : 0) +
         ",\"wake\":{\"on\":" + wake.enabled + ",\"time\":\"" + at + "\",\"days\":" + wake.days + ",\"lead\":" + wake.lead + "}" +
         ",\"clock\":\"" + clockText() + "\",\"ma\":" + milliampsNow + ",\"kept\":" + keptPercent + ",\"limit\":" + POWER_LIMIT_MA +
         ",\"wire\":" + (wireOk ? 1 : 0) + ",\"up\":" + String((uint32_t)(now / 1000)) + "}";
}

bool keyOk() {
  if (server.arg("key") == key) return true;
  server.send(403, "text/plain", "Wrong key. The board shows its key over USB when you send: status");
  return false;
}

// A press of "on" or "off" while the morning light is showing ends this morning's light.
void switchTo(bool on) {
  if (waking) wakeDismissed = true;
  look.on = on ? 1 : 0;
  sleepUntil = 0;
  saveSoon();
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://glowstrip.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key: %s\nlights: %d on GPIO %d%s\nnow: %s, brightness %d\n", key.c_str(), lights, PIN_DATA, wireOk ? "" : ". THE WIRE DID NOT START", waking ? "the wake-up light" : look.on ? "ON" : "off", look.bright);
    Serial.printf("power: about %lu mA by our sum, the limit is %d mA%s\n", (unsigned long)milliampsNow, POWER_LIMIT_MA, keptPercent < 100 ? ". The lights are dimmed to stay under it." : "");
    Serial.printf("clock: %s. wake-up light: %s\n", clockText().c_str(), wake.enabled ? "on" : "off");
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c.startsWith("lights ")) {
    String n = c.substring(7);
    n.trim();
    const long count = glow::readNumber(n.c_str(), 1, glow::LEDS_MOST);
    if (count < 0) { Serial.println("Not saved. Give the number of lights on your strip, 1 to 300, such as: lights 60"); return; }
    memset(pixels, 0, sizeof pixels);                  // lights past the new end go dark first
    const int was = lights;
    lights = was > count ? was : (int)count;
    show();
    lights = (int)count;
    prefs.putInt("lights", lights);
    Serial.printf("Saved: %d lights.\n", lights);
  } else if (c == "on" || c == "off") {
    switchTo(c == "on");
    Serial.println(c == "on" ? "On." : "Off.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | lights 60 | on | off | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  prefs.begin("glowstrip", false);
  glow::Look savedLook;
  if (prefs.getBytes("look", &savedLook, sizeof savedLook) == sizeof savedLook && savedLook.mode < glow::MODES && savedLook.bright >= 1 && savedLook.bright <= 100) look = savedLook;
  glow::Wake savedWake;
  if (prefs.getBytes("wake", &savedWake, sizeof savedWake) == sizeof savedWake && savedWake.minute < 1440 && savedWake.lead >= 1 && savedWake.lead <= 60) wake = savedWake;
  lights = prefs.getInt("lights", LED_COUNT);
  if (lights < 1 || lights > glow::LEDS_MOST) lights = 30;
  glow::readZone(ZONE_HOURS, zoneMinutes);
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
  wireOk = startWire();
  draw();                                              // the strip shows what it showed before the power went

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("glowstrip");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  configTime(0, 0, TIME_SERVER_1, TIME_SERVER_2);      // the clock runs in world time; the zone is added when it is read
  if (MDNS.begin("glowstrip")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/look", HTTP_POST, [] {
    if (!keyOk()) return;
    glow::Look next = look;
    if (server.hasArg("colour") && !glow::readColour(server.arg("colour").c_str(), next.r, next.g, next.b)) return server.send(400, "text/plain", "Give the colour as six signs, such as ff8800.");
    if (server.hasArg("bright")) {
      const long b = glow::readNumber(server.arg("bright").c_str(), 1, 100);
      if (b < 0) return server.send(400, "text/plain", "Give the brightness as 1 to 100.");
      next.bright = (uint8_t)b;
    }
    if (server.hasArg("mode")) {
      const long m = glow::readNumber(server.arg("mode").c_str(), 0, glow::MODES - 1);
      if (m < 0) return server.send(400, "text/plain", "There is no such look.");
      next.mode = (uint8_t)m;
    }
    const String to = server.arg("to");
    if (to.length() && to != "on" && to != "off") return server.send(400, "text/plain", "Say to=on or to=off.");
    look = next;
    if (to.length()) switchTo(to == "on");
    else saveSoon();
    server.send(200, "text/plain", look.on ? "On." : "Off.");
  });
  server.on("/api/sleep", HTTP_POST, [] {
    if (!keyOk()) return;
    const long minutes = glow::readNumber(server.arg("minutes").c_str(), 0, 180);
    if (minutes < 0) return server.send(400, "text/plain", "Give 1 to 180 minutes, or 0 to stop the timer.");
    if (minutes && !look.on) return server.send(400, "text/plain", "The light is off already.");
    sleepUntil = minutes ? nowMs() + (uint64_t)minutes * 60000 : 0;
    server.send(200, "text/plain", minutes ? "It fades out in the last minute and then goes off." : "The timer is stopped.");
  });
  server.on("/api/wake", HTTP_POST, [] {
    if (!keyOk()) return;
    const long minute = glow::readTime(server.arg("time").c_str()), days = glow::readNumber(server.arg("days").c_str(), 0, 127), lead = glow::readNumber(server.arg("lead").c_str(), 1, 60);
    const String to = server.arg("to");
    if (minute < 0) return server.send(400, "text/plain", "Give the time as hours and minutes, such as 06:30.");
    if (lead < 0) return server.send(400, "text/plain", "The light can start 1 to 60 minutes before.");
    if (days < 0 || (to == "on" && days == 0)) return server.send(400, "text/plain", "Pick at least one day.");
    if (to != "on" && to != "off") return server.send(400, "text/plain", "Say to=on or to=off.");
    wake.enabled = to == "on"; wake.minute = (uint16_t)minute; wake.days = (uint8_t)days; wake.lead = (uint8_t)lead;
    prefs.putBytes("wake", &wake, sizeof wake);
    server.send(200, "text/plain", !wake.enabled ? "The wake-up light is off." : clockSet() ? "Saved." : "Saved. The clock of the board is not set yet. Open this page once more in a moment.");
  });
  // The phone tells the board the time and its time zone, so the wake-up light works with no internet.
  server.on("/api/clock", HTTP_POST, [] {
    if (!keyOk()) return;
    const double unixTime = server.arg("unix").toDouble();
    long zone = server.arg("zone").toInt();
    if (unixTime < 1600000000.0 || unixTime > 4000000000.0 || zone < -720 || zone > 840) return server.send(400, "text/plain", "That is not a time.");
    const time_t have = time(nullptr);
    if (!clockSet() || have - (time_t)unixTime > 30 || (time_t)unixTime - have > 30) {       // only when the board has no time, or is far off
      struct timeval tv = {(time_t)unixTime, 0};
      settimeofday(&tv, nullptr);
    }
    if (zone != zoneMinutes) { zoneMinutes = zone; prefs.putLong("zone", zoneMinutes); }
    server.send(200, "text/plain", "The clock is set.");
  });
  server.begin();
  Serial.println("\nGlow Strip. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 200) typed += c;
  }
  server.handleClient();

  // the BOOT button switches the light by hand
  static uint32_t pressedAt = 0;
  const uint32_t ms = millis();
  if (digitalRead(BOOT_BUTTON) == LOW) {
    if (!pressedAt) pressedAt = ms | 1;
    else if (pressedAt != 1 && ms - pressedAt > 60) { switchTo(waking ? false : !look.on); pressedAt = 1; }
  } else if (pressedAt == 1 || (pressedAt && ms - pressedAt > 60)) {
    pressedAt = 0;
  }

  static uint64_t nextFrame = 0;
  const uint64_t now = nowMs();
  if (now >= nextFrame) { nextFrame = now + 33; draw(); }           // thirty pictures a second
  if (saveAt && now >= saveAt) { saveAt = 0; prefs.putBytes("look", &look, sizeof look); }
  digitalWrite(PIN_LED, !wireOk ? ((now / 150) % 2 ? HIGH : LOW) : WiFi.status() != WL_CONNECTED ? ((now / 1000) % 2 ? HIGH : LOW) : LOW);
  delay(2);
}
