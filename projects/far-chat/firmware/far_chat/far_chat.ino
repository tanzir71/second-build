// Far Chat: short text messages between ESP32 boards. No internet, no SIM card, no router.
// Each board makes a small Wi-Fi for the phone next to it. The boards talk to each other directly
// (ESP-NOW), and every board passes on what it hears, so a row of boards reaches further than one.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
// Put this same program on every board. The rules are in chat_logic.h.
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_timer.h>
#include <esp_wifi.h>

#include "config.h"
#include "chat_logic.h"
#include "page.h"

#define CORE3 (ESP_ARDUINO_VERSION_MAJOR >= 3)   // the esp32 core changed a few names in version 3

// Version 3 of the esp32 core tells us more about the sender. We do not need it.
#if CORE3
typedef const esp_now_recv_info_t *Sender;
#else
typedef const uint8_t *Sender;
#endif

static const uint8_t EVERYONE[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

Preferences prefs;
WebServer server(80);
chat::Mesh mesh;
struct Mail { uint8_t data[chat::PACKET_MAX]; uint8_t len; };
QueueHandle_t inbox;          // radio messages wait here until loop() has time for them
String apName, groupWord;
bool radioOk = false, wornOut = false;
uint16_t savedStarts = 0;
uint64_t lightUntil = 0, nextHello = 0;
uint32_t heard = 0;

static uint64_t nowMs() { return (uint64_t)(esp_timer_get_time() / 1000); }

// This runs inside the radio's own task, so it only puts the message in the queue.
void onRadio(Sender, const uint8_t *data, int len) {
  Mail m;
  if (len < (int)(chat::HEAD + chat::TAG) || len > (int)sizeof m.data) return;
  memcpy(m.data, data, len);
  m.len = (uint8_t)len;
  xQueueSend(inbox, &m, 0);
}

bool startRadio(const uint8_t mac[6]) {
  char name[40];
  snprintf(name, sizeof name, "%s-%02X%02X", AP_NAME, mac[4], mac[5]);
  apName = name;
  WiFi.softAP(apName.c_str(), strlen(AP_PASSWORD) >= 8 ? AP_PASSWORD : nullptr, RADIO_CHANNEL);
  esp_wifi_set_ps(WIFI_PS_NONE);                 // the radio never sleeps, or it would miss messages
#if LONG_RANGE
  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_LR);
#endif
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onRadio);
  esp_now_peer_info_t all = {};
  memcpy(all.peer_addr, EVERYONE, 6);
  all.channel = 0;                               // the channel the radio is on
  all.encrypt = false;                           // the lock is our own, in chat_logic.h
  return esp_now_add_peer(&all) == ESP_OK;
}

// ---------------------------------------------------------------- the page
void sendState() {
  const uint64_t now = nowMs();
  static char name[2 * chat::NAME_LEN + 2], text[2 * chat::TEXT_LEN + 2];
  String s;
  s.reserve(300 + mesh.kept() * 320);
  s += "{\"ap\":\"" + apName + "\",\"own\":" + String(groupWord != GROUP_WORD ? 1 : 0) + ",\"reach\":" + String(mesh.inReach(now)) + ",\"up\":" + String((uint32_t)(now / 1000)) +
       ",\"hops\":" + String(mesh.hops) + ",\"radio\":" + String(radioOk && !wornOut ? 1 : 0) + ",\"messages\":[";
  for (uint32_t i = 0; i < mesh.kept(); i++) {
    const chat::Line &l = mesh.line(i);
    chat::jsonText(l.name, name, sizeof name);
    chat::jsonText(l.text, text, sizeof text);
    s += String(i ? "," : "") + "{\"n\":" + String(l.n) + ",\"from\":\"" + name + "\",\"text\":\"" + text + "\",\"ago\":" + String((uint32_t)((now - l.at) / 1000)) + ",\"mine\":" + String(l.mine ? 1 : 0) +
         ",\"passed\":" + String(l.passed) + ",\"through\":" + String(l.through) + "}";
  }
  s += "]}";
  server.send(200, "application/json", s);
}

// Gives the reason when a message cannot go, or nullptr when it went.
const char *sendMessage(String name, String text) {
  name.trim();
  text.trim();
  if (!radioOk) return "The radio of this board did not start. Start the board again.";
  if (wornOut) return "This board has used up its message numbers. Put the program on it again with \"Erase All Flash\" switched on, and give the group a new word.";
  if (!name.length()) return "Type your name first.";
  if (!chat::Mesh::nameOk(name.c_str())) return "That name is too long, or has a sign that cannot be sent. A name holds 15 bytes: 15 English letters, or 5 Bangla letters.";
  if (!text.length()) return "Write something first.";
  if (!chat::Mesh::wordsOk(text.c_str())) return "Too long, or it has a sign that cannot be sent. A message holds 200 bytes: 200 English letters, or about 66 Bangla letters.";
  if (!mesh.say(name.c_str(), text.c_str(), nowMs())) return "Too many messages are waiting to go out. Try again in a moment.";
  return nullptr;
}

void usbCommand(String c) {
  c.trim();
  if (c == "status") {
    const uint64_t now = nowMs();
    Serial.printf("its own Wi-Fi: \"%s\", page http://192.168.4.1\n", apName.c_str());
    Serial.printf("group word: %s\n", groupWord == GROUP_WORD ? "the PUBLIC one from config.h. Anyone with this program can read along. Send: group and your own long word" : "your own");
    Serial.printf("radio: %s, channel %d, a message may be passed on %d times%s\n", !radioOk ? "DID NOT START" : wornOut ? "out of message numbers" : "working", RADIO_CHANNEL, mesh.hops, LONG_RANGE ? ", long range mode" : "");
    Serial.printf("other boards in reach: %d\n", mesh.inReach(now));
    Serial.printf("messages shown: %lu, passed on: %lu, packets heard: %lu, of them not ours or damaged: %lu\n", (unsigned long)mesh.shown, (unsigned long)mesh.passedOn, (unsigned long)heard, (unsigned long)mesh.refused);
  } else if (c == "list") {
    for (uint32_t i = 0; i < mesh.kept(); i++) Serial.printf("%s%s: %s\n", mesh.line(i).mine ? "(you) " : "", mesh.line(i).name, mesh.line(i).text);
    if (!mesh.kept()) Serial.println("No messages yet.");
  } else if (c.startsWith("say ")) {
    const char *why = sendMessage("USB", c.substring(4));
    Serial.println(why ? why : "Sent.");
  } else if (c == "group" || c.startsWith("group ")) {
    String word = c.substring(5);
    word.trim();
    if (word.length() && word.length() < 8) { Serial.println("Not saved. Use 8 letters or more. A whole sentence is best."); return; }
    if (word.length() > (unsigned)chat::WORD_MOST) { Serial.println("Not saved. 60 letters at most."); return; }
    if (word.length()) prefs.putString("group", word); else prefs.remove("group");
    Serial.println(word.length() ? "Saved. Give every board of your group the same word. Starting again." : "Back to the public word from config.h. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | list | say your message | group your own long word | group | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("farchat", false);
  inbox = xQueueCreate(8, sizeof(Mail));
  groupWord = prefs.getString("group", GROUP_WORD);

  // Every start gets a number of its own, so that no message number is ever used twice with one key.
  uint32_t starts = (uint32_t)prefs.getUShort("starts", 0) + 1;
  if (starts > 0xFFFF) { starts = 0xFFFF; wornOut = true; }
  savedStarts = (uint16_t)starts;
  prefs.putUShort("starts", savedStarts);

  uint8_t key[32], mac[6];
  chat::keyFromWord(groupWord.c_str(), key);     // 20,000 rounds: this takes a moment
  WiFi.mode(WIFI_AP_STA);
  WiFi.macAddress(mac);
  mesh.begin(mac, key, savedStarts, HOPS, (uint16_t)esp_random());
  if (wornOut) mesh.number = 0xFFFFFFFF;
  radioOk = startRadio(mac);

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", sendState);
  server.on("/api/send", HTTP_POST, [] {
    const char *why = sendMessage(server.arg("name"), server.arg("text"));
    if (why) server.send(400, "text/plain", why); else server.send(200, "text/plain", "Sent.");
  });
  server.begin();
  Serial.printf("\nFar Chat. Join the Wi-Fi \"%s\" with your phone and open http://192.168.4.1. Send \"status\" to see more.\n", apName.c_str());
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 300) typed += c;
  }

  const uint64_t now = nowMs();
  Mail m;
  while (xQueueReceive(inbox, &m, 0) == pdTRUE) {
    heard++;
    if (mesh.receive(m.data, m.len, now, esp_random()) == chat::Mesh::SHOWN) {
      const chat::Line &l = mesh.line(mesh.kept() - 1);
      Serial.printf("%s: %s\n", l.name, l.text);
      lightUntil = now + 3000;                   // the light is on for three seconds when a message comes in
    }
  }
  if (radioOk && now >= nextHello) {
    mesh.hello(now);
    nextHello = now + chat::HELLO_EVERY_MS - 2000 + esp_random() % 4000;
  }
  uint8_t packet[chat::PACKET_MAX];
  size_t len;
  while (radioOk && mesh.take(now, packet, len)) esp_now_send(EVERYONE, packet, len);
  if (mesh.starts() != savedStarts && !wornOut) { savedStarts = mesh.starts(); prefs.putUShort("starts", savedStarts); }

  server.handleClient();
  digitalWrite(PIN_LED, !radioOk ? ((now / 150) % 2 ? HIGH : LOW) : now < lightUntil ? HIGH : LOW);   // fast blinking: the radio did not start
  delay(2);
}
