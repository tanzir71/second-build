// Air Serial: read and type on another device's serial port from your phone, over Wi-Fi.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// Three wires go to the other device: ground, its TX to our RX2, its RX to our TX2.
// ONLY FOR DEVICES THAT WORK AT 3.3 VOLTS. 5 volts on RX2 damages the board.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "serial_logic.h"
#include "page.h"

Preferences prefs;
WebServer server(80);
WiFiServer tcp(TCP_PORT);
WiFiClient program;                    // the one program that is connected to the raw port
air::Ring heard;                       // the last part of what the other device said
String wifiName, key;
uint32_t speed = FIRST_SPEED;
uint64_t sent = 0;                     // bytes we passed on to the other device
bool tcpOn = false, tcpBegun = false;
uint32_t lastByteMs = 0;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

// A number that may be larger than the board's usual numbers, as text.
String big(uint64_t v) {
  char t[24];
  snprintf(t, sizeof t, "%llu", (unsigned long long)v);
  return t;
}

void toDevice(const uint8_t *p, size_t n) {
  Serial2.write(p, n);
  sent += n;
}

// ---------------------------------------------------------------- the page
void sendState() {
  static uint8_t bytes[4096];
  static char text[sizeof bytes * 6 + 1];
  uint64_t from = strtoull(server.arg("from").c_str(), nullptr, 10), start = 0;
  const size_t n = heard.read(from, bytes, sizeof bytes, start);
  air::jsonText(bytes, n, text, sizeof text);
  String s;
  s.reserve(strlen(text) + 200);
  s += "{\"speed\":" + String(speed) + ",\"total\":" + big(heard.total) + ",\"start\":" + big(start) + ",\"sent\":" + big(sent) + ",\"tcp\":" + String(!tcpOn ? 0 : program && program.connected() ? 2 : 1) +
       ",\"port\":" + String(TCP_PORT) + ",\"up\":" + String(upSeconds()) + ",\"text\":\"";
  s += text;
  s += "\"}";
  server.send(200, "application/json", s);
}

void sendLog() {
  server.sendHeader("Content-Disposition", "attachment; filename=\"airserial.txt\"");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/octet-stream", "");
  static uint8_t bytes[1024];
  uint64_t at = heard.oldest(), start = 0;
  for (;;) {
    const size_t n = heard.read(at, bytes, sizeof bytes, start);
    if (!n) break;
    server.sendContent((const char *)bytes, n);
    at = start + n;
  }
  server.sendContent("");
}

bool keyOk() {
  if (server.arg("key") == key) return true;
  server.send(403, "text/plain", "Wrong key. The board shows its key over USB when you send: status");
  return false;
}

bool setSpeed(long baud) {
  if (baud < 0 || !air::speedOk((uint32_t)baud)) return false;
  speed = (uint32_t)baud;
  Serial2.updateBaudRate(speed);
  prefs.putUInt("speed", speed);
  return true;
}

void setTcp(bool on) {
  tcpOn = on;
  prefs.putBool("tcp", on);
  if (on && !tcpBegun) { tcp.begin(); tcp.setNoDelay(true); tcpBegun = true; }
  if (!on) program.stop();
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://airserial.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key: %s\nspeed: %lu baud\nheard from the other device: %s bytes\nsent to it: %s bytes\n", key.c_str(), (unsigned long)speed, big(heard.total).c_str(), big(sent).c_str());
    Serial.printf("raw port %d for programs: %s\n", TCP_PORT, !tcpOn ? "off" : program && program.connected() ? "on, a program is connected" : "on, nobody connected");
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c.startsWith("speed ")) {
    Serial.println(setSpeed(c.substring(6).toInt()) ? "Saved." : "Not saved. The speeds are 300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 74880, 115200, 230400, 460800 and 921600.");
  } else if (c == "tcp on" || c == "tcp off") {
    setTcp(c == "tcp on");
    Serial.println(tcpOn ? "The raw port is on. Anyone on your Wi-Fi can now read and type on the other device." : "The raw port is off.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | speed 115200 | tcp on | tcp off | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("airserial", false);
  wifiName = prefs.getString("ssid", "");
  speed = prefs.getUInt("speed", FIRST_SPEED);
  if (!air::speedOk(speed)) speed = FIRST_SPEED;
  key = prefs.getString("key", "");
  if (key.length() != 6) {
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  Serial2.setRxBufferSize(8192);       // room for what arrives while the board is busy with the page
  Serial2.begin(speed, SERIAL_8N1, PIN_RX, PIN_TX);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("airserial");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("airserial")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", sendState);
  server.on("/log.txt", sendLog);
  server.on("/api/send", HTTP_POST, [] {
    if (!keyOk()) return;
    static uint8_t bytes[air::SEND_MOST + 2];
    int n;
    if (server.hasArg("hex")) {
      n = air::hexBytes(server.arg("hex").c_str(), bytes, air::SEND_MOST);
      if (n < 0) { server.send(400, "text/plain", "Hex is pairs of the signs 0 to 9 and a to f, at most " + String(air::SEND_MOST) + " pairs. For example: 1b 5b 41"); return; }
    } else {
      const String text = server.arg("text");
      if (text.length() > air::SEND_MOST) { server.send(400, "text/plain", "At most " + String(air::SEND_MOST) + " letters at a time."); return; }
      n = (int)text.length();
      memcpy(bytes, text.c_str(), n);
      n += (int)air::ending(server.arg("end").c_str(), bytes + n);
    }
    toDevice(bytes, (size_t)n);
    server.send(200, "text/plain", "Sent " + String(n) + (n == 1 ? " byte." : " bytes."));
  });
  server.on("/api/speed", HTTP_POST, [] {
    if (!keyOk()) return;
    if (setSpeed(server.arg("baud").toInt())) server.send(200, "text/plain", "The speed is now " + String(speed) + " baud.");
    else server.send(400, "text/plain", "That is not one of the speeds.");
  });
  server.begin();
  if (prefs.getBool("tcp", false)) setTcp(true);
  Serial.println("\nAir Serial. For devices of 3.3 volts only. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 120) typed += c;
  }

  static uint8_t buf[512];
  for (int turn = 0; turn < 16 && Serial2.available(); turn++) {       // from the other device: keep it, and pass it to the program
    const size_t n = Serial2.read(buf, sizeof buf);
    heard.push(buf, n);
    if (tcpOn && program && program.connected()) program.write(buf, n);
    lastByteMs = millis() | 1;
  }
  if (tcpOn) {
    if (tcp.hasClient()) { program.stop(); program = tcp.available(); program.setNoDelay(true); }   // a new program takes the place of the old one
    if (program && program.connected() && program.available()) {
      const int n = program.read(buf, sizeof buf);
      if (n > 0) toDevice(buf, (size_t)n);
    }
  }
  server.handleClient();

  const uint32_t ms = millis();
  const bool joined = WiFi.status() == WL_CONNECTED;
  digitalWrite(PIN_LED, !joined ? ((ms / 500) % 2 ? HIGH : LOW) : (lastByteMs && ms - lastByteMs < 60 ? HIGH : LOW));   // blinking: no Wi-Fi. Flickers: bytes arrive
  delay(1);
}
