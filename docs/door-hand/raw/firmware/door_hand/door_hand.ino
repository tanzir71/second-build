/*
  Door Hand: slides the bolt on the inside of a door, from a button or a phone.
  Board: ESP32 DevKit V1 ("ESP32 Dev Module"). Core: esp32 by Espressif, version 2 or 3. No extra libraries.
  MIT licence. Compiled, and the remote link is tested. NOT YET TESTED ON A REAL DOOR.
*/
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_random.h>
#include <esp_task_wdt.h>
#include <mbedtls/md.h>
#include <mqtt_client.h>

#include "bolt_logic.h"
#include "config.h"
#include "lock_protocol.h"
#include "page.h"

#define CORE3 (ESP_ARDUINO_VERSION_MAJOR >= 3)   // the esp32 core changed a few names in version 3

static void hmacSha256(const uint8_t *k, size_t kl, const uint8_t *m, size_t n, uint8_t out[32]) {
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), k, kl, m, n, out);
}
static uint32_t randomWord() { return esp_random(); }

lockproto::Link phoneLink(hmacSha256, randomWord);
Preferences prefs;
WebServer server(80);
esp_mqtt_client_handle_t mqtt = nullptr;
QueueHandle_t inbox;                 // messages wait here, so the motor never runs inside a network callback
struct Mail { char text[201]; };

BoltPlan plan;
bool planSaved = false;
float servoAt = 135;
bool awayUnlock = false;             // unlocking through the message server is off until the owner turns it on
bool fromAway = false;               // true while a message from the server is handled
String keyName[lockproto::KEYS];
String topicIn, topicOut;
char setupPass[13];

// ---- door and bolt -------------------------------------------------------------

bool closedFor(int pin) {            // reed switch, steady for 20 ms
  for (int i = 0; i < 10; i++) {
    if (digitalRead(pin) != LOW) return false;
    delay(2);
  }
  return true;
}
bool isLocked() { return closedFor(PIN_BOLT); }
bool isShut() { return closedFor(PIN_DOOR); }

std::string stateText() { return std::string(isLocked() ? "ok locked" : "ok unlocked") + (isShut() ? " closed" : " open"); }

// ---- servo -----------------------------------------------------------------------

void servoWrite(float deg) {
  servoAt = constrain(deg, 0.0f, SERVO_DEGREES);
  const float us = SERVO_MIN_US + (SERVO_MAX_US - SERVO_MIN_US) * servoAt / SERVO_DEGREES;
  ledcWrite(CORE3 ? PIN_SERVO : 0, (uint32_t)(us * 16384.0f / 20000.0f));  // 50 Hz, 14 bit
}

void servoMove(float target) {       // about 130 degrees per second, gentle on the bolt and the supply
  while (fabsf(target - servoAt) > 0.1f) {
    servoWrite(servoAt + constrain(target - servoAt, -2.0f, 2.0f));
    esp_task_wdt_reset();
    delay(15);
  }
  delay(250);
}

void beep(int times, int ms) {
  while (times--) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(ms);
    digitalWrite(PIN_BUZZER, LOW);
    delay(ms);
  }
}

// Slides the bolt, checks the bolt switch, and always goes back to rest so a hand can still slide it.
std::string turn(bool toLocked) {
  if (!planSaved || !plan.valid(SERVO_DEGREES)) return "err not-set-up";
  if (toLocked && !isShut()) {
    beep(3, 80);
    return "err door-open";
  }
  digitalWrite(PIN_LED, HIGH);
  bool done = isLocked() == toLocked;
  for (int tries = 0; !done && tries < 2; tries++) {
    servoMove(toLocked ? plan.lock : plan.unlock);
    servoMove(plan.rest);
    done = isLocked() == toLocked;
  }
  digitalWrite(PIN_LED, LOW);
  beep(done ? 1 : 5, done ? 60 : 150);
  Serial.printf("%s: %s\n", toLocked ? "lock" : "unlock", done ? "done" : "STUCK");
  return done ? stateText() : "err jammed";
}

std::string act(const std::string &cmd, int key) {
  Serial.printf("phone \"%s\" asks: %s\n", keyName[key].c_str(), cmd.c_str());
  if (cmd == "lock") return turn(true);
  if (cmd == "unlock") return fromAway && !awayUnlock ? "err away-off" : turn(false);
  if (cmd == "state") return stateText();
  return "err unknown";
}

// ---- network ---------------------------------------------------------------------

void onMqtt(void *, esp_event_base_t, int32_t id, void *data) {
  auto *e = (esp_mqtt_event_handle_t)data;
  if (id == MQTT_EVENT_CONNECTED) {
    esp_mqtt_client_subscribe(mqtt, topicIn.c_str(), 0);
    Serial.println("message server: connected");
  } else if (id == MQTT_EVENT_DISCONNECTED) {
    Serial.println("message server: not connected");
  } else if (id == MQTT_EVENT_DATA && e->current_data_offset == 0 && e->data_len == e->total_data_len && e->data_len <= 200) {
    Mail m = {};
    memcpy(m.text, e->data, e->data_len);
    xQueueSend(inbox, &m, 0);        // when the box is full the message is dropped
  }
}

void startMqtt() {
  static String host, user, pass, uri;
  host = prefs.getString("host", "");
  if (host.isEmpty()) return;
  user = prefs.getString("user", "");
  pass = prefs.getString("mpass", "");
  const int port = prefs.getInt("port", 8883);
  uri = String(port == 1883 ? "mqtt://" : "mqtts://") + host + ":" + port;  // 1883 only for a server at home
  esp_mqtt_client_config_t c = {};
#if CORE3
  c.broker.address.uri = uri.c_str();
  if (port != 1883) c.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
  if (user.length()) c.credentials.username = user.c_str();
  if (pass.length()) c.credentials.authentication.password = pass.c_str();
#else
  c.uri = uri.c_str();
  if (port != 1883) c.crt_bundle_attach = arduino_esp_crt_bundle_attach;
  if (user.length()) c.username = user.c_str();
  if (pass.length()) c.password = pass.c_str();
#endif
  mqtt = esp_mqtt_client_init(&c);
  esp_mqtt_client_register_event(mqtt, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, onMqtt, nullptr);
  esp_mqtt_client_start(mqtt);
}

void startNetwork() {
  const String ssid = prefs.getString("ssid", "");
  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("doorhand");
    WiFi.begin(ssid.c_str(), prefs.getString("pass", "").c_str());
  } else {                           // no home Wi-Fi: the lock makes its own, for phones near the door
    WiFi.mode(WIFI_AP);
    WiFi.softAP("DoorHand", setupPass);
  }
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/m", HTTP_POST, [] {
    const String b = server.arg("plain");
    const std::string a = phoneLink.handle(std::string(b.c_str(), b.length()), millis(), act);
    if (a.empty()) delay(300);
    server.send(a.empty() ? 403 : 200, "text/plain", a.c_str());
  });
  server.begin();
}

// ---- set-up over USB ---------------------------------------------------------------
// Keys and passwords can only be set with a cable, never over the network.

String askUser(const char *question) {
  Serial.print(question);
  Serial.print(" ");
  String s;
  for (;;) {
    esp_task_wdt_reset();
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

void printPhoneCode(int i, const uint8_t *k) {
  const String host = prefs.getString("host", "");
  Serial.printf("Phone code for \"%s\". It opens the door, so send it to nobody:\n", keyName[i].c_str());
  Serial.printf("DH1|%s|%d|%s|%s|%s|%s\n", phoneLink.lockId.c_str(), i, lockproto::hex(k, 16).c_str(),
                host.length() ? prefs.getString("wss", "").c_str() : "", prefs.getString("user", "").c_str(), prefs.getString("mpass", "").c_str());
}

void savePlan() {
  if (!plan.valid(SERVO_DEGREES)) return (void)Serial.printf("Not saved. Rest has to lie between lock and unlock, all from 0 to %.0f.\n", SERVO_DEGREES);
  prefs.putFloat("rest", plan.rest);
  prefs.putFloat("lock", plan.lock);
  prefs.putFloat("unlock", plan.unlock);
  planSaved = true;
  Serial.printf("Saved. rest %.0f, lock %.0f, unlock %.0f\n", plan.rest, plan.lock, plan.unlock);
}

void usbCommand(String line) {
  line.trim();
  const int sp = line.indexOf(' ');
  const String c = sp < 0 ? line : line.substring(0, sp), v = sp < 0 ? "" : line.substring(sp + 1);
  char slot[4] = "k0";
  if (c == "status") {
    Serial.printf("lock id %s\nbolt switch: %s\ndoor switch: %s\nangles: rest %.0f, lock %.0f, unlock %.0f (%s)\nunlock from away: %s\nwifi: %s, address %s\n",
                  phoneLink.lockId.c_str(), isLocked() ? "locked" : "not locked", isShut() ? "shut" : "open", plan.rest, plan.lock, plan.unlock,
                  planSaved ? "saved" : "NOT SAVED", awayUnlock ? "on" : "off", WiFi.status() == WL_CONNECTED ? "connected" : "not connected", WiFi.localIP().toString().c_str());
    for (int i = 0; i < lockproto::KEYS; i++) if (phoneLink.hasKey(i)) Serial.printf("key %d: %s\n", i, keyName[i].c_str());
  } else if (c == "go") {
    servoMove(v.toFloat());
    Serial.printf("servo at %.0f\n", servoAt);
  } else if (c == "rest" || c == "lock" || c == "unlock") {
    if (v.isEmpty()) { if (c == "rest") servoMove(plan.rest); else turn(c == "lock"); return; }
    (c == "rest" ? plan.rest : c == "lock" ? plan.lock : plan.unlock) = v.toFloat();
    Serial.println("Set. Send \"save\" to keep it.");
  } else if (c == "save") {
    savePlan();
  } else if (c == "away") {
    awayUnlock = v == "on";
    prefs.putBool("away", awayUnlock);
    Serial.printf("Unlock from away is %s. Locking and checking from away always work.\n", awayUnlock ? "ON: a phone far from home can open this door" : "off");
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Wi-Fi name (empty = make its own Wi-Fi):"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Send \"restart\".");
  } else if (c == "server") {
    prefs.putString("host", askUser("Message server name, like mqtt.example.org (empty = home only):"));
    const int port = askUser("Port for the lock (8883 is usual):").toInt();
    prefs.putInt("port", port > 0 ? port : 8883);
    prefs.putString("wss", askUser("Address for phones, like wss://mqtt.example.org:8884/mqtt :"));
    prefs.putString("user", askUser("User name:"));
    prefs.putString("mpass", askUser("Password:"));
    Serial.println("Saved. Send \"restart\", then make new phone codes.");
  } else if (c == "addkey") {
    int i = 0;
    while (i < lockproto::KEYS && phoneLink.hasKey(i)) i++;
    if (i == lockproto::KEYS) return (void)Serial.println("All 4 keys are in use. Remove one first.");
    if (v.isEmpty()) return (void)Serial.println("Give it a name: addkey Rina");
    uint8_t k[16];
    esp_fill_random(k, sizeof k);
    phoneLink.setKey(i, k);
    keyName[i] = v.substring(0, 20);
    slot[1] = '0' + i;
    prefs.putBytes(slot, k, 16);
    slot[0] = 'n';
    prefs.putString(slot, keyName[i]);
    printPhoneCode(i, k);
  } else if (c == "removekey") {
    const int i = v.toInt();
    if (v.isEmpty() || i < 0 || i >= lockproto::KEYS || !phoneLink.hasKey(i)) return (void)Serial.println("Which one? Send \"status\" for the numbers.");
    phoneLink.removeKey(i);
    slot[1] = '0' + i;
    prefs.remove(slot);
    Serial.println("Removed. That phone can no longer open the door.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | go 135 | rest 135 | lock 206 | unlock 64 | save | lock | unlock | away off | wifi | server | addkey NAME | removekey 0 | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BOLT, INPUT_PULLUP);
  pinMode(PIN_DOOR, INPUT_PULLUP);
  Serial.begin(115200);
  prefs.begin("door", false);

  String id = prefs.getString("id", "");
  if (id.length() != 12) {
    uint8_t b[6];
    esp_fill_random(b, sizeof b);
    id = lockproto::hex(b, 6).c_str();
    prefs.putString("id", id);
  }
  phoneLink.lockId = id.c_str();
  topicIn = "doorhand/" + id + "/in";
  topicOut = "doorhand/" + id + "/out";
  String ap = prefs.getString("ap", "");
  if (ap.length() != 12) {
    uint8_t b[6];
    esp_fill_random(b, sizeof b);
    ap = lockproto::hex(b, 6).c_str();
    prefs.putString("ap", ap);
  }
  strlcpy(setupPass, ap.c_str(), sizeof setupPass);
  char slot[4] = "k0";
  for (int i = 0; i < lockproto::KEYS; i++) {
    uint8_t k[16];
    slot[0] = 'k';
    slot[1] = '0' + i;
    if (prefs.getBytes(slot, k, 16) != 16) continue;
    phoneLink.setKey(i, k);
    slot[0] = 'n';
    keyName[i] = prefs.getString(slot, "");
  }
  planSaved = prefs.isKey("rest");
  plan.rest = prefs.getFloat("rest", plan.rest);
  plan.lock = prefs.getFloat("lock", plan.lock);
  plan.unlock = prefs.getFloat("unlock", plan.unlock);
  awayUnlock = prefs.getBool("away", false);

  // Start at rest. After a power cut in the middle of a move this also frees the knob.
  servoAt = plan.rest;
#if CORE3
  ledcAttach(PIN_SERVO, 50, 14);
#else
  ledcSetup(0, 50, 14);
  ledcAttachPin(PIN_SERVO, 0);
#endif
  servoWrite(plan.rest);

  inbox = xQueueCreate(4, sizeof(Mail));
  startNetwork();
  startMqtt();
  Serial.printf("\nDoor Hand, lock id %s\n", id.c_str());
  if (prefs.getString("ssid", "").isEmpty()) Serial.printf("Its own Wi-Fi: \"DoorHand\", password %s, page http://192.168.4.1\n", setupPass);
  Serial.println("Send \"help\" for the commands.");

#if CORE3
  esp_task_wdt_config_t w = {.timeout_ms = 20000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&w) != ESP_OK) esp_task_wdt_init(&w);
#else
  esp_task_wdt_init(20, true);
#endif
  esp_task_wdt_add(nullptr);
}

void loop() {
  esp_task_wdt_reset();
  server.handleClient();

  Mail m;
  if (xQueueReceive(inbox, &m, 0) == pdTRUE) {
    fromAway = true;
    const std::string a = phoneLink.handle(m.text, millis(), act);
    fromAway = false;
    if (!a.empty() && mqtt) esp_mqtt_client_publish(mqtt, topicOut.c_str(), a.data(), a.size(), 0, 0);
  }

  static uint32_t downSince = 0;     // the inside button: press to lock or unlock
  static bool handled = false;
  if (digitalRead(PIN_BUTTON) == LOW) {
    if (!downSince) downSince = millis() | 1;
    if (!handled && millis() - downSince > 40) {
      handled = true;
      turn(!isLocked());             // the button is inside the room, so it may always unlock
    }
  } else {
    downSince = 0;
    handled = false;
  }

  // There is no "lock by itself after a while". An inside bolt has no keyhole outside,
  // so a door that locks behind you can lock you out.

  static uint32_t lastWifi = 0;
  if (WiFi.getMode() == WIFI_STA && WiFi.status() != WL_CONNECTED && millis() - lastWifi > 30000) {
    lastWifi = millis();
    WiFi.reconnect();
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(5);
}
