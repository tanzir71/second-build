// Wire Scope: watches up to eight wires at once and draws what they do, on a page on your phone.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// ONLY FOR SIGNALS OF 3.3 VOLTS OR LESS. 5 volts on a channel pin damages the board.
// It reads the eight pins up to a million times a second, and keeps only the moments when one changed.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <soc/gpio_reg.h>

#include "config.h"
#include "scope_logic.h"
#include "page.h"

static_assert(PIN_CH1 == 16 && PIN_CH2 == 17 && PIN_CH3 == 18 && PIN_CH4 == 19 && PIN_CH5 == 21 && PIN_CH6 == 22 && PIN_CH7 == 23 && PIN_CH8 == 4,
              "The channel pins are fixed. If you move them, change pack() in scope_logic.h too.");

Preferences prefs;
WebServer server(80);
scope::Capture cap;
String wifiName;
uint32_t captures = 0;
int serialCh = 0;                      // 0: do not read any channel as serial text
uint32_t serialBaud = 9600;
volatile uint8_t testWanted = 0;       // 0 off, 1 a square wave, 2 a text. The task below makes it so
uint8_t testNow = 0;

static inline uint8_t pins() { return scope::pack(REG_READ(GPIO_IN_REG)); }

// The test signal lives on the other half of the chip, so that it goes on while a capture runs.
void testTask(void *) {
  for (;;) {
    if (testWanted != testNow) {
      if (testNow == 1) ledcDetachPin(PIN_TEST);
      if (testNow == 2) Serial1.end();
      testNow = testWanted;
      if (testNow == 0) pinMode(PIN_TEST, INPUT);
      if (testNow == 1) { ledcSetup(0, 1000, 8); ledcAttachPin(PIN_TEST, 0); ledcWrite(0, 64); }     // 1,000 times a second, a quarter of the time high
      if (testNow == 2) Serial1.begin(9600, SERIAL_8N1, -1, PIN_TEST);
    }
    if (testNow == 2) Serial1.print("Wire Scope\n");
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// Waits for the trigger if there is one, then samples. False: the trigger never came.
bool capture(uint32_t rate, uint32_t ms, uint8_t mask, int trigger, bool rising) {
  uint8_t before = pins() & mask;                                       // the levels the capture starts from
  if (trigger >= 0) {
    const uint8_t bit = (uint8_t)(1 << trigger);
    const uint32_t began = millis();
    for (uint32_t n = 0;; n++) {
      const uint8_t now = pins();
      if (((now ^ before) & bit) && ((now & bit) != 0) == rising) break;
      before = now & mask;                                              // kept from just before the change, so the change itself is in the capture
      if ((n & 0x3FF) == 0 && millis() - began > TRIGGER_WAIT_S * 1000UL) return false;
    }
  }
  const uint32_t cycles = getCpuFrequencyMhz() * 1000000UL / rate;      // processor steps between two samples
  const uint32_t total = scope::samplesFor(rate, ms);
  const bool quiet = rate >= scope::QUIET_FROM;
  digitalWrite(PIN_LED, HIGH);
  cap.begin(rate, mask, before);
  if (quiet) portDISABLE_INTERRUPTS();                                  // nothing may interrupt a fast capture. It is short
  uint32_t next = ESP.getCycleCount() + cycles;
  for (uint32_t i = 1; i < total; i++) {
    while ((int32_t)(ESP.getCycleCount() - next) < 0) {}
    next += cycles;
    if (!cap.sample(i, pins() & mask)) break;
  }
  if (quiet) portENABLE_INTERRUPTS();
  digitalWrite(PIN_LED, LOW);
  captures++;
  return true;
}

// ---------------------------------------------------------------- the page
void sendState() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String s;
  s.reserve(2600);
  s += "{\"rate\":" + String(cap.rate) + ",\"samples\":" + String(cap.samples) + ",\"mask\":" + String(cap.mask) + ",\"first\":" + String(cap.first) + ",\"full\":" + String(cap.full ? 1 : 0) +
       ",\"captures\":" + String(captures) + ",\"test\":" + String(testWanted) + ",\"stats\":[";
  for (int ch = 0; ch < scope::CHANNELS; ch++) {
    const scope::Stats m = scope::measure(cap, ch);
    s += String(ch ? "," : "") + "{\"rises\":" + String(m.rises) + ",\"falls\":" + String(m.falls) + ",\"hz100\":" + String(m.even() ? m.hz100(cap.rate) : 0) + ",\"high\":" + String(m.high) + "}";
  }
  s += "],\"serial\":{\"ch\":" + String(serialCh) + ",\"baud\":" + String(serialBaud);
  if (serialCh && cap.rate) {
    static uint8_t bytes[400];
    uint32_t bad = 0, cut = 0;
    const int n = scope::serialRead(cap, serialCh - 1, serialBaud, bytes, sizeof bytes, bad, cut);
    s += ",\"slow\":" + String(n < 0 ? 1 : 0) + ",\"bytes\":" + String(n < 0 ? 0 : n) + ",\"bad\":" + String(bad) + ",\"cut\":" + String(cut) + ",\"text\":\"";
    for (int i = 0; i < n; i++) {
      const uint8_t b = bytes[i];
      if (b == '"' || b == '\\') { s += '\\'; s += (char)b; }
      else if (b == '\n') s += "\\n";
      else if (b >= 0x20 && b < 0x7F) s += (char)b;
      else s += "\\u00b7";                                              // a middle dot for what is not a letter. The hex line has the truth
    }
    s += "\",\"hex\":\"";
    for (int i = 0; i < n; i++) { char h[4]; snprintf(h, sizeof h, "%s%02x", i ? " " : "", bytes[i]); s += h; }
    s += "\"";
  }
  s += "},\"changes\":[";
  server.sendContent(s);
  static char buf[1400];
  size_t n = 0;
  for (uint32_t i = 0; i < cap.count; i++) {
    n += (size_t)snprintf(buf + n, sizeof buf - n, "%s[%lu,%u]", i ? "," : "", (unsigned long)cap.t[i], cap.v[i]);
    if (n > sizeof buf - 24) { server.sendContent(buf, n); n = 0; }
  }
  if (n) server.sendContent(buf, n);
  server.sendContent("]}");
  server.sendContent("");                                               // the end of the answer
}

void sendFile() {
  if (!cap.rate) { server.send(404, "text/plain", "Nothing was captured yet."); return; }
  server.sendHeader("Content-Disposition", "attachment; filename=\"capture.vcd\"");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/plain", "");
  static char buf[1400];
  size_t n = scope::vcdHead(buf, sizeof buf, cap);
  for (uint32_t i = 0; i < cap.count; i++) {
    if (n > sizeof buf - 64) { server.sendContent(buf, n); n = 0; }
    n += scope::vcdStep(buf + n, sizeof buf - n, cap, i);
  }
  if (n > sizeof buf - 64) { server.sendContent(buf, n); n = 0; }
  n += scope::vcdEnd(buf + n, sizeof buf - n, cap);
  server.sendContent(buf, n);
  server.sendContent("");
}

void handleCapture() {
  const uint32_t rate = (uint32_t)server.arg("rate").toInt(), ms = (uint32_t)server.arg("ms").toInt();
  const int mask = server.arg("mask").toInt(), trig = server.arg("trig").toInt();
  if (!cap.t || !cap.v) { server.send(500, "text/plain", "The board has no room for a capture. Start it again."); return; }
  if (!scope::rateOk(rate)) { server.send(400, "text/plain", "That is not one of the rates."); return; }
  if (ms < 1 || ms > scope::longestMs(rate)) { server.send(400, "text/plain", "At this rate a capture is 1 to " + String(scope::longestMs(rate)) + " thousandths of a second long."); return; }
  if (mask < 1 || mask > 255 || trig < 0 || trig > scope::CHANNELS) { server.send(400, "text/plain", "Pick at least one channel."); return; }
  if (trig && !(mask & (1 << (trig - 1)))) { server.send(400, "text/plain", "Channel " + String(trig) + " starts the capture, so it has to be one of the channels you capture."); return; }
  if (!capture(rate, ms, (uint8_t)mask, trig - 1, server.arg("edge") != "fall")) {
    server.send(409, "text/plain", "Channel " + String(trig) + " did not change in " + String(TRIGGER_WAIT_S) + " seconds. Nothing was captured.");
    return;
  }
  server.send(200, "text/plain", cap.full ? "The wires changed more often than the board has room for. The capture stops early." : "Captured.");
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

void setTest(uint8_t mode) {
  testWanted = mode;
  prefs.putUChar("test", mode);
}

void usbCommand(String c) {
  c.trim();
  if (c == "status") {
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. Send \"wifi\" to set it.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://wirescope.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("test signal on pin D%d: %s\n", PIN_TEST, testWanted == 1 ? "a square wave, 1,000 times a second" : testWanted == 2 ? "the text \"Wire Scope\" at 9600 baud" : "off");
    Serial.printf("the eight channels right now, 1 first: ");
    const uint8_t now = pins();
    for (int ch = 0; ch < scope::CHANNELS; ch++) Serial.print(now & (1 << ch) ? '1' : '0');
    Serial.printf("\ncaptures so far: %lu\n", (unsigned long)captures);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "test off" || c == "test square" || c == "test text") {
    setTest(c.endsWith("square") ? 1 : c.endsWith("text") ? 2 : 0);
    Serial.println("Done.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | test off | test square | test text | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  for (int ch = 0; ch < scope::CHANNELS; ch++) pinMode(scope::GPIO_OF[ch], INPUT);    // plain inputs: they put nothing on the wire they watch
  Serial.begin(115200);
  prefs.begin("wirescope", false);
  wifiName = prefs.getString("ssid", "");
  cap.t = (uint32_t *)malloc(sizeof(uint32_t) * scope::MAX_CHANGES);
  cap.v = (uint8_t *)malloc(scope::MAX_CHANGES);
  testWanted = prefs.getUChar("test", 0) % 3;
  xTaskCreatePinnedToCore(testTask, "test", 3072, nullptr, 1, nullptr, 0);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("wirescope");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("wirescope")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", sendState);
  server.on("/capture.vcd", sendFile);
  server.on("/api/capture", HTTP_POST, handleCapture);
  server.on("/api/serial", HTTP_POST, [] {
    const int ch = server.arg("ch").toInt();
    const long baud = server.arg("baud").toInt();
    if (ch < 0 || ch > scope::CHANNELS || baud < 50 || baud > 1000000) { server.send(400, "text/plain", "Pick a channel, and a speed from 50 to 1,000,000."); return; }
    serialCh = ch;
    serialBaud = (uint32_t)baud;
    server.send(200, "text/plain", ch ? "Read." : "Not reading serial text.");
  });
  server.on("/api/test", HTTP_POST, [] {
    const int mode = server.arg("mode").toInt();
    if (mode < 0 || mode > 2) { server.send(400, "text/plain", "The test signal is off, a square wave or a text."); return; }
    setTest((uint8_t)mode);
    server.send(200, "text/plain", mode ? "The test signal is on pin D" + String(PIN_TEST) + "." : "The test signal is off.");
  });
  server.begin();
  Serial.println("\nWire Scope. For signals of 3.3 volts or less only. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 120) typed += c;
  }
  server.handleClient();
  if (WiFi.status() != WL_CONNECTED) digitalWrite(PIN_LED, (millis() / 500) % 2 ? HIGH : LOW);   // blinking: no Wi-Fi. It is also on during a capture
  else digitalWrite(PIN_LED, LOW);
  delay(2);
}
