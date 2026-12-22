// Blue Bridge: hears Bluetooth thermometers and other small sensors, and puts their readings on your network.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module",
// and set Tools > Partition Scheme to "Huge APP". No other library.
//
// The readings are on a page at bluebridge.local, and as JSON for other programs. If you run an MQTT
// broker, they go there too. The board only listens to Bluetooth. It connects to no sensor.
#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "bridge_logic.h"
#include "mqtt_small.h"
#include "page.h"

struct Heard { uint8_t mac[6]; int8_t rssi; uint8_t len; uint8_t data[62]; };
QueueHandle_t heardQueue;              // from the Bluetooth task to loop()
Preferences prefs;
WebServer server(80);
WiFiClient broker;
bridge::Table table;
bridge::Hidden hidden;                 // sensors a person asked not to see
String wifiName, key, brokerHost, brokerUser, brokerPass;
uint16_t brokerPort = 1883;
volatile uint32_t messages = 0;        // every Bluetooth message, from a sensor or not: shows that the radio works
volatile bool listening = false;
uint32_t dropped = 0;                  // readings from sensors that found no place in the table

enum BrokerState : uint8_t { OFF, WAITING, ASKED, ON, REFUSED };
BrokerState state = OFF;
int refusedWhy = 0;
uint32_t stateAt = 0, pingAt = 0;       // when the state began, and when the last ping went out

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

class Listener : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    messages++;
    const uint8_t *p = device.getPayload();
    const size_t n = device.getPayloadLength();
    size_t len;
    if (!bridge::serviceData(p, n, 0xFCD2, len) && !bridge::serviceData(p, n, 0x181A, len)) return;
    Heard h;
    memcpy(h.mac, device.getAddress().getNative(), 6);
    h.rssi = (int8_t)device.getRSSI();
    h.len = (uint8_t)(n > sizeof h.data ? sizeof h.data : n);
    memcpy(h.data, p, h.len);
    xQueueSend(heardQueue, &h, 0);     // a full queue drops this one. The sensor says it again soon
  }
};

void listenDone(BLEScanResults) { listening = false; }

void listen() {
  BLEScan *scan = BLEDevice::getScan();
  scan->clearResults();
  listening = scan->start(10, listenDone, false);      // ten seconds, then loop() starts it again
}

String idOf(const uint8_t *mac) {
  char t[13];
  bridge::macText(mac, t);
  return t;
}

String nameOf(const uint8_t *mac) {
  const String k = "n" + idOf(mac);
  return prefs.isKey(k.c_str()) ? prefs.getString(k.c_str(), "") : String();
}

const char *kindName(uint8_t k) {
  return k == bridge::BTHOME ? "BTHome" : k == bridge::ATC ? "atc1441" : k == bridge::PVVX ? "pvvx" : k == bridge::LOCKED ? "BTHome, encrypted" : "";
}

// 2346 becomes "23.46"
String hundredths(long v) {
  char t[16];
  snprintf(t, sizeof t, "%s%ld.%02ld", v < 0 ? "-" : "", labs(v) / 100, labs(v) % 100);
  return t;
}

String stateJson() {
  const uint32_t now = upSeconds();
  String s;
  s.reserve(200 + table.count * 220);
  s += "{\"up\":" + String(now) + ",\"messages\":" + String((uint32_t)messages) + ",\"dropped\":" + String(dropped) + ",\"mqtt\":" + String((int)state) +
       ",\"why\":\"" + String(state == REFUSED ? mqtt::refusal(refusedWhy) : "") + "\",\"broker\":\"" + brokerHost + "\",\"sensors\":[";
  for (int i = 0; i < table.count; i++) {
    const bridge::Sensor &t = table.s[i];
    const bridge::Reading &r = t.r;
    if (i) s += ',';
    s += "{\"id\":\"" + idOf(t.mac) + "\",\"name\":\"" + nameOf(t.mac) + "\",\"kind\":\"" + kindName(t.kind) + "\",\"has\":" + String(r.has) + ",\"t\":" + String(r.temp) + ",\"h\":" + String(r.hum) +
         ",\"b\":" + String(r.batt) + ",\"mv\":" + String(r.mv) + ",\"p\":" + String(r.press) + ",\"l\":" + String(r.lux) + ",\"m\":" + String(r.moist) + ",\"c\":" + String(r.co2) +
         ",\"o\":" + String(r.open ? 1 : 0) + ",\"mo\":" + String(r.motion ? 1 : 0) + ",\"rssi\":" + String(t.rssi) + ",\"ago\":" + String(now - t.heard) + "}";
  }
  return s + "]}";
}

// ---------------------------------------------------------------- the broker
bool sendToBroker(const uint8_t *p, size_t n) { return n && broker.write(p, n) == n; }

bool publish(const String &topic, const String &text, bool keep) {
  static uint8_t out[640];
  return sendToBroker(out, mqtt::publish(out, sizeof out, topic.c_str(), text.c_str(), text.length(), keep));
}

// The values of one sensor as one line of JSON. Only what the sensor really sends is in it.
String valuesJson(const bridge::Sensor &t) {
  const bridge::Reading &r = t.r;
  String s = "{";
  if (r.has & bridge::TEMP) s += "\"t\":" + hundredths(r.temp) + ",";
  if (r.has & bridge::HUM) s += "\"h\":" + hundredths(r.hum) + ",";
  if (r.has & bridge::BATT) s += "\"b\":" + String(r.batt) + ",";
  if (r.has & bridge::VOLT) s += "\"mv\":" + String(r.mv) + ",";
  if (r.has & bridge::PRESS) s += "\"p\":" + hundredths(r.press) + ",";
  if (r.has & bridge::LUX) s += "\"l\":" + hundredths(r.lux) + ",";
  if (r.has & bridge::MOIST) s += "\"m\":" + hundredths(r.moist) + ",";
  if (r.has & bridge::CO2) s += "\"c\":" + String(r.co2) + ",";
  if (r.has & bridge::OPEN) s += "\"o\":" + String(r.open ? 1 : 0) + ",";
  if (r.has & bridge::MOTION) s += "\"mo\":" + String(r.motion ? 1 : 0) + ",";
  return s + "\"rssi\":" + String(t.rssi) + "}";
}

// Tells Home Assistant what one value of one sensor is. It then shows up there with no typing.
bool announce(const bridge::Sensor &t, const char *field, const char *title, const char *unit, const char *deviceClass, bool yesNo) {
  const String id = idOf(t.mac);
  String name = nameOf(t.mac);
  if (!name.length()) name = "Sensor " + id.substring(8);
  String s = "{\"name\":\"" + String(title) + "\",\"stat_t\":\"" MQTT_TOPIC "/" + id + "\",\"avty_t\":\"" MQTT_TOPIC "/status\",\"uniq_id\":\"bb_" + id + "_" + field + "\",\"dev_cla\":\"" + deviceClass + "\",\"exp_aft\":900,";
  if (yesNo) s += "\"val_tpl\":\"{{ 'ON' if value_json." + String(field) + " == 1 else 'OFF' }}\",";
  else s += "\"val_tpl\":\"{{ value_json." + String(field) + " }}\",\"unit_of_meas\":\"" + unit + "\",\"stat_cla\":\"measurement\",";
  s += "\"dev\":{\"ids\":[\"bb_" + id + "\"],\"name\":\"" + name + "\",\"mf\":\"Second Build\",\"mdl\":\"Blue Bridge, " + kindName(t.kind) + "\"}}";
  return publish(String("homeassistant/") + (yesNo ? "binary_sensor" : "sensor") + "/bb_" + id + "_" + field + "/config", s, true);
}

bool announceAll(const bridge::Sensor &t) {
  const uint16_t has = t.r.has;
  bool ok = true;
  if (has & bridge::TEMP) ok &= announce(t, "t", "Temperature", "\xC2\xB0" "C", "temperature", false);
  if (has & bridge::HUM) ok &= announce(t, "h", "Humidity", "%", "humidity", false);
  if (has & bridge::BATT) ok &= announce(t, "b", "Battery", "%", "battery", false);
  if (has & bridge::PRESS) ok &= announce(t, "p", "Pressure", "hPa", "pressure", false);
  if (has & bridge::LUX) ok &= announce(t, "l", "Light", "lx", "illuminance", false);
  if (has & bridge::MOIST) ok &= announce(t, "m", "Moisture", "%", "moisture", false);
  if (has & bridge::CO2) ok &= announce(t, "c", "Carbon dioxide", "ppm", "carbon_dioxide", false);
  if (has & bridge::OPEN) ok &= announce(t, "o", "Open", "", "opening", true);
  if (has & bridge::MOTION) ok &= announce(t, "mo", "Motion", "", "motion", true);
  return ok;
}

void brokerLost(uint32_t now) {
  broker.stop();
  state = WAITING;
  stateAt = now;
}

void brokerWork(uint32_t now) {
  if (!brokerHost.length()) { state = OFF; return; }
  if (WiFi.status() != WL_CONNECTED) { if (state == ON || state == ASKED) brokerLost(now); if (state == OFF) state = WAITING; return; }
  if (state == OFF) { state = WAITING; stateAt = now - 60; }
  if (state == WAITING || state == REFUSED) {
    if (now - stateAt < (state == REFUSED ? 300u : 30u)) return;          // try again after half a minute, or five minutes after a "no"
    stateAt = now;
    if (!broker.connect(brokerHost.c_str(), brokerPort, 3000)) { state = WAITING; return; }
    uint8_t out[400];
    const String id = "bluebridge-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    if (!sendToBroker(out, mqtt::connect(out, sizeof out, id.c_str(), brokerUser.c_str(), brokerPass.c_str(), 60, MQTT_TOPIC "/status", "offline"))) return brokerLost(now);
    state = ASKED;
    return;
  }
  if (state == ASKED) {
    if (broker.available() >= 4) {
      uint8_t in[4];
      broker.read(in, 4);
      const int code = mqtt::connack(in, 4);
      if (code != 0) { refusedWhy = code; broker.stop(); state = REFUSED; stateAt = now; return; }
      state = ON;
      stateAt = pingAt = now;
      for (int i = 0; i < table.count; i++) { table.s[i].announced = false; table.s[i].fresh = true; table.s[i].sentAt = now - SEND_EVERY_S; }
      publish(MQTT_TOPIC "/status", "online", true);
    } else if (now - stateAt > 8 || !broker.connected()) brokerLost(now);
    return;
  }
  // ON
  while (broker.available()) broker.read();                              // we asked to hear nothing. Only answers to our pings arrive
  if (!broker.connected()) return brokerLost(now);
  if (now - pingAt >= 30) { uint8_t p[2]; pingAt = now; if (!sendToBroker(p, mqtt::ping(p))) return brokerLost(now); }
  for (int i = 0; i < table.count; i++) {
    bridge::Sensor &t = table.s[i];
    if (!t.fresh || !t.r.has || now - t.sentAt < SEND_EVERY_S) continue;
    if (HA_DISCOVERY && !t.announced) { if (!announceAll(t)) return brokerLost(now); t.announced = true; }
    if (!publish(String(MQTT_TOPIC "/") + idOf(t.mac), valuesJson(t), false)) return brokerLost(now);
    t.fresh = false;
    t.sentAt = now;
    return;                                                              // one sensor per turn, so the page stays quick
  }
}

// ---------------------------------------------------------------- the page and the USB cable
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

// Takes the first word off the front of a line.
String firstWord(String &line) {
  line.trim();
  const int sp = line.indexOf(' ');
  const String w = sp < 0 ? line : line.substring(0, sp);
  line = sp < 0 ? "" : line.substring(sp + 1);
  return w;
}

bool giveName(const String &id, const String &name, String &why) {
  uint8_t mac[6];
  if (!bridge::macFrom(id.c_str(), mac) || table.find(mac) < 0) { why = "No sensor with that address is in the list."; return false; }
  if (!bridge::nameOk(name.c_str())) { why = "A name is 1 to 20 letters, with none of these: \" \\ < > &"; return false; }
  prefs.putString(("n" + idOf(mac)).c_str(), name);
  table.s[table.find(mac)].announced = false;                            // Home Assistant hears the new name
  table.s[table.find(mac)].fresh = true;
  return true;
}

// Takes a sensor off the list and keeps it off, also when it is heard again.
bool hide(const String &id) {
  uint8_t mac[6];
  if (!bridge::macFrom(id.c_str(), mac) || !table.forget(mac)) return false;
  prefs.remove(("n" + idOf(mac)).c_str());
  hidden.add(mac);
  prefs.putBytes("hidden", &hidden, sizeof hidden);
  return true;
}

void usbCommand(String c) {
  c.trim();
  String rest = c;
  const String first = firstWord(rest);
  if (c == "status") {
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. Send \"wifi\" to set it.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://bluebridge.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key: %s\nBluetooth messages heard: %lu\nsensors in the list: %d, hidden: %d\n", key.c_str(), (unsigned long)messages, table.count, hidden.count);
    if (!brokerHost.length()) Serial.println("broker: none. The page works without one.");
    else Serial.printf("broker: %s port %u, %s%s\n", brokerHost.c_str(), brokerPort, state == ON ? "connected" : state == REFUSED ? "REFUSED: " : "not connected", state == REFUSED ? mqtt::refusal(refusedWhy) : "");
  } else if (c == "list") {
    if (!table.count) Serial.println("No sensor heard yet.");
    for (int i = 0; i < table.count; i++) {
      const bridge::Sensor &t = table.s[i];
      Serial.printf("%s  %-20s %-8s", idOf(t.mac).c_str(), nameOf(t.mac).c_str(), kindName(t.kind));
      if (t.r.has & bridge::TEMP) Serial.printf("  %s C", hundredths(t.r.temp).c_str());
      if (t.r.has & bridge::HUM) Serial.printf("  %s %%", hundredths(t.r.hum).c_str());
      if (t.r.has & bridge::BATT) Serial.printf("  battery %u %%", t.r.batt);
      Serial.printf("  %lu s ago\n", (unsigned long)(upSeconds() - t.heard));
    }
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (first == "name") {
    const String id = firstWord(rest);
    String why;
    Serial.println(giveName(id, rest, why) ? "Saved." : why);
  } else if (first == "hide") {
    Serial.println(hide(firstWord(rest)) ? "Hidden. Send unhide to see all hidden sensors again." : "No sensor with that address is in the list.");
  } else if (c == "unhide") {
    hidden = bridge::Hidden();
    prefs.remove("hidden");
    Serial.println("Nothing is hidden any more. The sensors come back as they are heard.");
  } else if (first == "mqtt") {
    const String host = firstWord(rest);
    if (!host.length()) { Serial.println("Say: mqtt, the broker's name or number, and if needed a port, a user name and a password. Or: mqtt off"); return; }
    if (host == "off") { prefs.remove("mhost"); brokerHost = ""; broker.stop(); state = OFF; Serial.println("The broker is off."); return; }
    const String port = firstWord(rest), user = firstWord(rest), pass = firstWord(rest);
    if (port.length() && (port.toInt() < 1 || port.toInt() > 65535)) { Serial.println("Not saved. The port is a number from 1 to 65535. The usual one is 1883."); return; }
    prefs.putString("mhost", host);
    prefs.putUShort("mport", port.length() ? (uint16_t)port.toInt() : 1883);
    prefs.putString("muser", user);
    prefs.putString("mpass", pass);
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | list | wifi | name <address> <name> | hide <address> | unhide | mqtt <broker> [port] [user] [password] | mqtt off | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("bluebridge", false);
  wifiName = prefs.getString("ssid", "");
  brokerHost = prefs.getString("mhost", "");
  brokerPort = prefs.getUShort("mport", 1883);
  brokerUser = prefs.getString("muser", "");
  brokerPass = prefs.getString("mpass", "");
  key = prefs.getString("key", "");
  if (key.length() != 6) {
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  bridge::Hidden saved;
  if (prefs.getBytesLength("hidden") == sizeof saved && prefs.getBytes("hidden", &saved, sizeof saved) == sizeof saved && saved.sound()) hidden = saved;
  heardQueue = xQueueCreate(12, sizeof(Heard));

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("bluebridge");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("bluebridge")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/name", HTTP_POST, [] {
    if (!keyOk()) return;
    String why;
    if (giveName(server.arg("id"), server.arg("name"), why)) server.send(200, "text/plain", "Saved.");
    else server.send(400, "text/plain", why);
  });
  server.on("/api/hide", HTTP_POST, [] {
    if (!keyOk()) return;
    if (hide(server.arg("id"))) server.send(200, "text/plain", "Hidden. To see hidden sensors again, send unhide over USB.");
    else server.send(400, "text/plain", "That sensor is not in the list any more.");
  });
  server.begin();

  BLEDevice::init("");
  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new Listener, true);   // true: tell us every time, not only the first
  scan->setActiveScan(false);                               // listen only. Ask nobody anything
  scan->setInterval(192);                                   // of every 120 ms it listens for 40 ms,
  scan->setWindow(64);                                      // and leaves the rest of the radio to its Wi-Fi
  listen();
  Serial.println("\nBlue Bridge. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 200) typed += c;
  }
  server.handleClient();
  if (!listening) listen();

  const uint32_t now = upSeconds();
  static uint32_t lastHeard = 0;
  Heard h;
  while (xQueueReceive(heardQueue, &h, 0) == pdTRUE) {
    bridge::Reading r;
    const bridge::Kind kind = bridge::read(h.data, h.len, r);
    if (kind == bridge::NONE || hidden.has(h.mac)) continue;
    if (table.note(h.mac, kind, r, h.rssi, now) < 0) dropped++;
    else lastHeard = now;
  }
  brokerWork(now);

  const uint32_t ms = millis();
  const bool joined = WiFi.status() == WL_CONNECTED;
  digitalWrite(PIN_LED, !joined ? ((ms / 500) % 2 ? HIGH : LOW) : (lastHeard && now - lastHeard < 60 ? HIGH : LOW));   // blinking: no Wi-Fi. On: a sensor was heard in the last minute
  delay(5);
}
