// Room Tell: one small board in each room. Together they tell you which room your keys, your bag or
// your cat's collar tag is in. With one board alone: here, or not here.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module",
// and set Tools > Partition Scheme to "Huge APP". No other library.
//
// Each board listens for the Bluetooth signal of the things you named, and tells the other boards on
// your Wi-Fi how loud it hears them. The room that hears a thing loudest has it. There is no server
// and nothing leaves your home network. The boards only listen to Bluetooth. They connect to nothing.
#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_timer.h>

#include "config.h"
#include "room_logic.h"
#include "page.h"

struct Heard { uint8_t mac[6]; int8_t rssi; bool random; char name[rooms::NAME]; };
QueueHandle_t heardQueue;              // from the Bluetooth task to loop()
Preferences prefs;
WebServer server(80);
WiFiUDP udp;
rooms::House house;
String wifiName, key;
char host[40];
bool roomNamed = false;
IPAddress roomIp[rooms::MAX_ROOMS];    // where the board of each other room is, for a link on the page
volatile uint32_t messages = 0;        // every Bluetooth message: shows that the radio works
volatile bool listening = false;
bool unsaved = false;                  // the list changed because another board said so
uint32_t unsavedAt = 0, toldAt = 0, restartAt = 0, lastOurs = 0;

// A copy of the addresses we follow, for the Bluetooth task. Everything else gets through only when it is close.
portMUX_TYPE followLock = portMUX_INITIALIZER_UNLOCKED;
uint8_t follow[rooms::MAX_THINGS][6];
int followCount = 0;

// Seconds since the start, plus a little, so that "40 seconds ago" is never before zero.
static uint32_t nowS() { return (uint32_t)(esp_timer_get_time() / 1000000) + 1000; }

void copyFollow() {
  portENTER_CRITICAL(&followLock);
  followCount = 0;
  for (int i = 0; i < house.things.count; i++)
    if (!house.things.t[i].gone) memcpy(follow[followCount++], house.things.t[i].mac, 6);
  portEXIT_CRITICAL(&followLock);
}

void saveThings() {
  prefs.putBytes("things", &house.things, sizeof(rooms::Things));
  copyFollow();
  unsaved = false;
  toldAt = 0;                          // tell the other boards right away
}

class Listener : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    messages++;
    Heard h;
    memset(&h, 0, sizeof h);
    memcpy(h.mac, device.getAddress().getNative(), 6);
    h.rssi = (int8_t)device.getRSSI();
    bool ours = false;
    portENTER_CRITICAL(&followLock);
    for (int i = 0; i < followCount && !ours; i++) ours = !memcmp(follow[i], h.mac, 6);
    portEXIT_CRITICAL(&followLock);
    if (!ours && h.rssi < NEAR_RSSI) return;                 // not one of ours and not close: none of our business
    const esp_ble_addr_type_t type = device.getAddressType();
    h.random = type == BLE_ADDR_TYPE_RANDOM || type == BLE_ADDR_TYPE_RPA_RANDOM;
    if (device.haveName()) strncpy(h.name, device.getName().c_str(), rooms::NAME - 1);
    xQueueSend(heardQueue, &h, 0);     // a full queue drops this one. The thing says it again soon
  }
};

void listenDone(BLEScanResults) { listening = false; }

void listen() {
  BLEScan *scan = BLEDevice::getScan();
  scan->clearResults();
  listening = scan->start(10, listenDone, false);            // ten seconds, then loop() starts it again
}

String idOf(const uint8_t *mac) {
  char t[13];
  rooms::macText(mac, t);
  return t;
}

// Tells every board on the home network what this one knows and hears.
void tell(uint32_t now) {
  static char out[900];
  const size_t n = house.format(out, sizeof out, now);
  const IPAddress ip = WiFi.localIP(), mask = WiFi.subnetMask();
  IPAddress all;
  for (int i = 0; i < 4; i++) all[i] = (uint8_t)(ip[i] | (uint8_t)~mask[i]);
  udp.beginPacket(all, SHARE_PORT);
  udp.write((const uint8_t *)out, n);
  udp.endPacket();
}

void hearBoards(uint32_t now) {
  static char in[900];
  for (int k = 0; k < 4; k++) {        // at most four messages a turn, so the page stays quick
    if (udp.parsePacket() <= 0) return;
    const int n = udp.read(in, sizeof in - 1);
    if (n <= 0 || udp.remoteIP() == WiFi.localIP()) continue;
    house.lastFrom = -1;
    if (house.parse(in, (size_t)n, now)) {
      copyFollow();
      if (!unsaved) { unsaved = true; unsavedAt = now; }
    }
    if (house.lastFrom > 0) roomIp[house.lastFrom] = udp.remoteIP();
  }
}

String stateJson() {
  const uint32_t now = nowS();
  String s;
  s.reserve(1800);
  s += "{\"room\":\"" + String(house.room[0]) + "\",\"named\":" + String(roomNamed ? 1 : 0) + ",\"host\":\"" + host + "\",\"up\":" + String(now - 1000) +
       ",\"same\":" + String(house.sameName ? 1 : 0) + ",\"messages\":" + String((uint32_t)messages) + ",\"things\":[";
  bool first = true;
  for (int i = 0; i < house.things.count; i++) {
    const rooms::Thing &t = house.things.t[i];
    if (t.gone) continue;
    const rooms::Where &w = house.where[i];
    if (!first) s += ',';
    first = false;
    // state 0: never heard. 1: in a room. 2: no board hears it
    s += "{\"id\":\"" + idOf(t.mac) + "\",\"name\":\"" + t.name + "\",\"state\":" + String(!w.ever ? 0 : w.room >= 0 ? 1 : 2) + ",\"room\":\"" + String(w.ever && w.room >= 0 ? house.room[w.room] : "") +
         "\",\"since\":" + String(w.ever ? now - w.since : 0) + ",\"ago\":" + String(w.ever ? now - w.lastAny : 0) + ",\"heard\":[";
    bool f2 = true;
    for (int r = 0; r < rooms::MAX_ROOMS; r++) {
      const rooms::Sight &g = house.seen[i][r];
      if (!house.roomUsed[r] || !g.has || now - g.at > rooms::FRESH) continue;
      if (!f2) s += ',';
      f2 = false;
      s += "{\"room\":\"" + String(house.room[r]) + "\",\"rssi\":" + String(g.rssi8 / 8) + ",\"ago\":" + String(now - g.at) + "}";
    }
    s += "]}";
  }
  s += "],\"rooms\":[";
  first = true;
  for (int r = 1; r < rooms::MAX_ROOMS; r++) {
    if (!house.roomUsed[r]) continue;
    if (!first) s += ',';
    first = false;
    s += "{\"name\":\"" + String(house.room[r]) + "\",\"ago\":" + String(now - house.roomHeard[r]) + ",\"ip\":\"" + roomIp[r].toString() + "\"}";
  }
  s += "],\"near\":[";
  for (int k = 0; k < house.nearCount; k++) {
    const rooms::Near &n = house.near[k];
    if (k) s += ',';
    s += "{\"id\":\"" + idOf(n.mac) + "\",\"name\":\"" + n.name + "\",\"rssi\":" + String(n.rssi) + ",\"fixed\":" + String(n.fixed ? 1 : 0) + "}";
  }
  return s + "]}";
}

// ---------------------------------------------------------------- changes, from the page or the USB cable
bool addThing(const String &id, const String &name, String &why) {
  uint8_t mac[6];
  if (!rooms::macFrom(id.c_str(), mac)) { why = "An address is twelve of the signs 0 to 9 and a to f."; return false; }
  if (!rooms::nameOk(name.c_str())) { why = "A name is 1 to 15 plain letters, with none of these: \" \\ < > &"; return false; }
  for (int k = 0; k < house.nearCount; k++)
    if (!memcmp(house.near[k].mac, mac, 6) && !house.near[k].fixed) { why = "This thing changes its address every few minutes, so it cannot be followed. Phones and most trackers of the big brands do that."; return false; }
  if (house.put(mac, name.c_str()) < 0) { why = "The list is full. It holds " + String(rooms::MAX_THINGS) + " things. Forget one first."; return false; }
  saveThings();
  return true;
}

bool forgetThing(const String &id) {
  uint8_t mac[6];
  if (!rooms::macFrom(id.c_str(), mac) || !house.forget(mac)) return false;
  saveThings();
  return true;
}

bool nameRoom(const String &name) {
  if (!house.setRoom(name.c_str())) return false;
  prefs.putString("room", name);
  restartAt = millis() | 1;            // the board starts again, to take its new name on the network
  return true;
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

// Takes the first word off the front of a line.
String firstWord(String &line) {
  line.trim();
  const int sp = line.indexOf(' ');
  const String w = sp < 0 ? line : line.substring(0, sp);
  line = sp < 0 ? "" : line.substring(sp + 1);
  line.trim();
  return w;
}

void usbCommand(String c) {
  c.trim();
  String rest = c;
  const String first = firstWord(rest);
  const uint32_t now = nowS();
  if (c == "status") {
    Serial.printf("room: %s%s\n", house.room[0], roomNamed ? "" : "  (not named yet. Send: room, a space, and a name)");
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. Send \"wifi\" to set it.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://%s.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str(), host);
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key: %s\nBluetooth messages heard: %lu\nthings followed: %d\n", key.c_str(), (unsigned long)messages, house.things.live());
    int others = 0;
    for (int r = 1; r < rooms::MAX_ROOMS; r++) others += house.roomUsed[r];
    Serial.printf("other boards heard: %d\n", others);
    if (house.sameName) Serial.println("ANOTHER BOARD HAS THE SAME ROOM NAME. Give each board its own name.");
  } else if (c == "list") {
    if (!house.things.live()) Serial.println("No thing is followed yet. Hold one against the board and send: near");
    for (int i = 0; i < house.things.count; i++) {
      const rooms::Thing &t = house.things.t[i];
      const rooms::Where &w = house.where[i];
      if (t.gone) continue;
      Serial.printf("%s  %-15s  %s\n", idOf(t.mac).c_str(), t.name, !w.ever ? "not heard yet" : w.room < 0 ? "no board hears it" : house.room[w.room]);
    }
  } else if (c == "near") {
    if (!house.nearCount) Serial.println("Nothing new is close. Hold the thing against the board, wait ten seconds, and send near again.");
    for (int k = 0; k < house.nearCount; k++) {
      const rooms::Near &n = house.near[k];
      Serial.printf("%s  signal %d  %-15s  %s\n", idOf(n.mac).c_str(), n.rssi, n.name, n.fixed ? "can be followed" : "changes its address, cannot be followed");
    }
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (first == "room") {
    if (nameRoom(rest)) Serial.println("Saved. Starting again.");
    else Serial.println("Not saved. A name is 1 to 15 plain letters, for example: room Kitchen");
  } else if (first == "add") {
    const String id = firstWord(rest);
    String why;
    Serial.println(addThing(id, rest, why) ? "Saved. The other boards learn it in a few seconds." : why);
  } else if (first == "forget") {
    Serial.println(forgetThing(firstWord(rest)) ? "Forgotten, on every board." : "No thing with that address is in the list.");
  } else if (c == "clear") {
    house.things = rooms::Things();
    for (int i = 0; i < rooms::MAX_THINGS; i++) house.clearThing(i);
    saveThings();
    Serial.println("This board's list is empty. Another board that is on will teach it the list again: clear every board, or switch the others off first.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | list | near | add <address> <name> | forget <address> | room <name> | wifi | clear | restart");
  }
  (void)now;
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("roomtell", false);
  wifiName = prefs.getString("ssid", "");
  roomNamed = prefs.isKey("room") && house.setRoom(prefs.getString("room", "").c_str());
  rooms::hostFor(house.room[0], roomNamed, host, sizeof host);
  rooms::Things saved;
  if (prefs.getBytesLength("things") == sizeof saved && prefs.getBytes("things", &saved, sizeof saved) == sizeof saved && saved.sound()) house.things = saved;
  copyFollow();
  key = prefs.getString("key", "");
  if (key.length() != 6) {
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  heardQueue = xQueueCreate(16, sizeof(Heard));

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(host);
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin(host)) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/add", HTTP_POST, [] {
    if (!keyOk()) return;
    String why;
    if (addThing(server.arg("id"), server.arg("name"), why)) server.send(200, "text/plain", "Saved. The other boards learn it in a few seconds.");
    else server.send(400, "text/plain", why);
  });
  server.on("/api/forget", HTTP_POST, [] {
    if (!keyOk()) return;
    if (forgetThing(server.arg("id"))) server.send(200, "text/plain", "Forgotten, on every board.");
    else server.send(400, "text/plain", "That thing is not in the list any more.");
  });
  server.on("/api/room", HTTP_POST, [] {
    if (!keyOk()) return;
    if (nameRoom(server.arg("name"))) {
      char next[40];
      rooms::hostFor(house.room[0], true, next, sizeof next);
      server.send(200, "text/plain", String("Saved. The board starts again. From now on its page is at http://") + next + ".local");
    } else server.send(400, "text/plain", "A name is 1 to 15 plain letters, with none of these: \" \\ < > &");
  });
  server.begin();

  BLEDevice::init("");
  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new Listener, true);   // true: tell us every time, not only the first
  scan->setActiveScan(false);                               // listen only. Ask nobody anything
  scan->setInterval(192);                                   // of every 120 ms it listens for 40 ms,
  scan->setWindow(64);                                      // and leaves the rest of the radio to its Wi-Fi
  listen();
  Serial.println("\nRoom Tell. Send \"status\" to see more.");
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

  const uint32_t now = nowS();
  Heard h;
  while (xQueueReceive(heardQueue, &h, 0) == pdTRUE)
    if (house.heard(h.mac, h.rssi, h.random, h.name[0] ? h.name : nullptr, now) >= 0) lastOurs = now;

  const bool joined = WiFi.status() == WL_CONNECTED;
  static bool wasJoined = false;
  if (joined && !wasJoined) { udp.stop(); udp.begin(SHARE_PORT); toldAt = 0; }
  wasJoined = joined;
  if (joined) {
    hearBoards(now);
    if (!toldAt || now - toldAt >= SHARE_EVERY_S) { tell(now); toldAt = now; }
  }
  static uint32_t decidedAt = 0;
  if (now != decidedAt) { decidedAt = now; house.decide(now); }
  if (unsaved && now - unsavedAt >= 5) saveThings();          // not at once: a storm of messages must not wear out the storage
  if (restartAt && millis() - restartAt > 600) ESP.restart();

  const uint32_t ms = millis();
  digitalWrite(PIN_LED, !joined ? ((ms / 500) % 2 ? HIGH : LOW) : (lastOurs && now - lastOurs < 10 ? HIGH : LOW));   // blinking: no Wi-Fi. On: this board hears one of your things
  delay(5);
}
