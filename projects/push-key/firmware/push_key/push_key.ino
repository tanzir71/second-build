// Push Key: press the button on an ESP32, and a message lands on your phone or a web address is called.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// One press, two presses and a long hold each call their own web address. You set them over the USB cable.
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_timer.h>

#include "config.h"
#include "hook_logic.h"
#include "press_logic.h"

Preferences prefs;
press::Button button;
hook::Action action[hook::SLOTS];
hook::Outbox outbox;
String wifiName;
uint32_t showUntil = 0;
bool showGood = false;
int lastCode = 0;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static const char *slotKey(int i) { static const char *k[hook::SLOTS] = {"a1", "a2", "a3"}; return k[i]; }
static const char *slotName(int i) { static const char *n[hook::SLOTS] = {"one press", "two presses", "a long hold"}; return n[i]; }

int sendOver(HTTPClient &http, const hook::Action &a) {
  if (!a.text[0]) return http.GET();
  http.addHeader("Content-Type", "text/plain; charset=utf-8");
  return http.POST((uint8_t *)a.text, strlen(a.text));
}

// Calls the web address. With a text it sends the text, without one it only asks for the page.
int call(const hook::Action &a) {
  if (WiFi.status() != WL_CONNECTED) return -1;
  HTTPClient http;
  http.setConnectTimeout(ANSWER_WITHIN);
  http.setTimeout(ANSWER_WITHIN);
  int code = -1;
  if (!strncmp(a.url, "https://", 8)) {
    WiFiClientSecure c;
    c.setInsecure();                  // it does not check who the server is. See the guide
    if (http.begin(c, a.url)) code = sendOver(http, a);
    http.end();
  } else {
    WiFiClient c;
    if (http.begin(c, a.url)) code = sendOver(http, a);
    http.end();
  }
  return code;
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
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\"\n", wifiName.c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    for (int i = 0; i < hook::SLOTS; i++) {
      if (!action[i].url[0]) Serial.printf("%d  %-12s (empty)\n", i + 1, slotName(i));
      else Serial.printf("%d  %-12s %s  %s%s%s\n", i + 1, slotName(i), action[i].url, action[i].text[0] ? "\"" : "(no text)", action[i].text, action[i].text[0] ? "\"" : "");
    }
    Serial.printf("sent: %lu, given up: %lu, waiting: %d, last answer: %d\n", (unsigned long)outbox.sent, (unsigned long)outbox.lost, outbox.count, lastCode);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c.startsWith("set ")) {
    int slot;
    hook::Action a;
    if (!hook::parseSet(c.c_str() + 4, slot, a)) {
      Serial.printf("Not saved. Write: set 1 https://address text to send. The number is 1 to %d, the address has no spaces, the text is up to %d letters.\n", hook::SLOTS, hook::MAX_TEXT);
      return;
    }
    action[slot] = a;
    prefs.putBytes(slotKey(slot), &a, sizeof a);
    Serial.printf("Saved for %s.\n", slotName(slot));
  } else if (c.startsWith("clear ") && c.length() == 7 && c[6] >= '1' && c[6] < '1' + hook::SLOTS) {
    const int i = c[6] - '1';
    action[i] = hook::Action{};
    prefs.remove(slotKey(i));
    Serial.printf("Nothing happens on %s now.\n", slotName(i));
  } else if (c.startsWith("try ") && c.length() == 5 && c[4] >= '1' && c[4] < '1' + hook::SLOTS) {
    const int i = c[4] - '1';
    if (!action[i].url[0]) { Serial.println("That one is empty."); return; }
    const int code = call(action[i]);
    if (code < 0) Serial.println(WiFi.status() == WL_CONNECTED ? "No answer from that address." : "Not sent: no Wi-Fi.");
    else Serial.printf("The answer was %d. %s\n", code, hook::goodAnswer(code) ? "That means yes." : "That means no: check the address.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | set 1 https://address text | clear 1 | try 1 | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  prefs.begin("pushkey", false);
  for (int i = 0; i < hook::SLOTS; i++) {
    hook::Action a{};
    if (prefs.getBytes(slotKey(i), &a, sizeof a) == sizeof a) {
      a.url[hook::MAX_URL] = a.text[hook::MAX_TEXT] = 0;
      if (hook::urlOk(a.url) && hook::plain(a.text)) action[i] = a;
    }
  }
  button.gapMs = PRESS_GAP;
  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("pushkey");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  Serial.println("\nPush Key. Send \"status\" to see what each press does.");
}

void loop() {
  const uint32_t ms = millis(), now = upSeconds();
  const bool wifi = WiFi.status() == WL_CONNECTED;

  const int what = button.tick(digitalRead(BOOT_BUTTON) == LOW, ms);
  const int slot = what == 1 ? 0 : what == 2 ? 1 : what == press::LONG_HOLD || what == press::VERY_LONG_HOLD ? 2 : -1;
  if (slot >= 0) {
    if (!action[slot].url[0]) Serial.printf("Nothing is set for %s.\n", slotName(slot));
    else if (!outbox.add(slot, now)) Serial.println("Not kept: six presses are waiting already.");
    else Serial.printf("Pressed: %s.\n", slotName(slot));
  }

  const int due = outbox.due(now);
  if (due >= 0) {
    digitalWrite(PIN_LED, HIGH);
    lastCode = call(action[due]);
    const bool ok = hook::goodAnswer(lastCode);
    if (outbox.done(ok, upSeconds())) {
      Serial.println(ok ? "Sent." : "Given up after four tries.");
      showGood = ok;
      showUntil = millis() + (ok ? 1200 : 3000);
    } else {
      Serial.printf("Not sent (%d). It tries again.\n", lastCode);
    }
  }

  // The light: on for a second after a message went out, fast blinking after one was given up,
  // on while you hold the button long enough, slow blinking while there is no Wi-Fi.
  bool light = !wifi && (ms / 500) % 2;
  if (outbox.count) light = true;
  if (button.holding(ms) >= 1) light = true;
  if (showUntil) {
    if ((int32_t)(millis() - showUntil) >= 0) showUntil = 0;
    else light = showGood ? true : (ms / 90) % 2;
  }
  digitalWrite(PIN_LED, light);

  static uint32_t lastJoin = 0;
  if (wifiName.length() && !wifi && ms - lastJoin > 30000) { lastJoin = ms; WiFi.reconnect(); }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(4);
}
