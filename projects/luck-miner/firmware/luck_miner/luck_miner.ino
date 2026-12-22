// Luck Miner: an ESP32 that mines Bitcoin on its own, as a lottery ticket. It will almost surely never win.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
//
// It asks a solo pool for work, tries tens of thousands of numbers a second, and shows on its page
// how fast it is and how long one block would take on average. You give it a Bitcoin address over
// the USB cable. It never needs, and must never be given, a private key or seed words.
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#include "config.h"
#include "miner_logic.h"
#include "page.h"

enum { NO_WIFI, NO_ADDRESS, CONNECTING, WORKING, REFUSED, NO_POOL };

Preferences prefs;
WebServer server(80);
WiFiClient pool;
String wifiName, address, poolHost;
uint16_t poolPort = POOL_PORT;

// What the two hashing tasks work on. The part that talks to the pool fills it in.
struct Shared {
  miner::Work work;
  char id[64], timeHex[9];
  uint8_t extra2[miner::MAX_EXTRA];
  double need;
};
struct Share {
  char id[64], timeHex[9];
  uint8_t extra2[miner::MAX_EXTRA];
  uint32_t nonce;
  double difficulty;
};
SemaphoreHandle_t lock;
QueueHandle_t found;
Shared shared;
volatile uint32_t generation = 0;      // goes up whenever the work changes
volatile bool haveWork = false;
volatile uint32_t done[2] = {0, 0};    // tries, counted by each task
volatile float bestOf[2] = {0, 0};

miner::Pool terms;
miner::Job job;
miner::Doc doc;
static char line[6144];
size_t lineLen = 0;
bool lineTooLong = false, haveJob = false, authorized = false;
int mode = NO_WIFI;
uint32_t retryAt = 0, heardAt = 0, jobAt = 0, extraCount = 0, nextId = 100, wait = 5;
uint32_t accepted = 0, rejected = 0, jobs = 0, skipped = 0, blocks = 0, showUntil = 0;
double network = 0, tries = 0, rate = 0;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }

// Builds the header for the job in hand and gives it to the hashing tasks.
void giveWork() {
  uint8_t h[80];
  xSemaphoreTake(lock, portMAX_DELAY);
  memset(shared.extra2, 0, sizeof shared.extra2);
  for (size_t i = 0; i < terms.extra2Len && i < 4; i++) shared.extra2[terms.extra2Len - 1 - i] = (uint8_t)(extraCount >> (8 * i));
  miner::header(job, terms, shared.extra2, h);
  miner::prepare(h, shared.work);
  strlcpy(shared.id, job.id, sizeof shared.id);
  strlcpy(shared.timeHex, job.timeHex, sizeof shared.timeHex);
  shared.need = terms.difficulty;
  haveWork = true;
  generation++;
  xSemaphoreGive(lock);
}

void stopWork() {
  xSemaphoreTake(lock, portMAX_DELAY);
  haveWork = false;
  generation++;
  xSemaphoreGive(lock);
}

// One of these runs on each half of the chip. Each takes its own half of the four billion nonces.
void hashTask(void *arg) {
  const int me = (int)(intptr_t)arg;
  static Shared mine[2];
  uint32_t seen = 0xffffffff, nonce = 0;
  bool work = false;
  uint8_t hash[32];
  for (;;) {
    if (seen != generation) {
      xSemaphoreTake(lock, portMAX_DELAY);
      mine[me] = shared;
      seen = generation;
      work = haveWork;
      xSemaphoreGive(lock);
      nonce = me ? 0x80000000u : 0;
    }
    if (!work) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    for (int k = 0; k < 4096; k++, nonce++) {
      if (!miner::tryNonce(mine[me].work, nonce, hash)) continue;
      const double d = miner::difficultyOf(hash);
      if (d > bestOf[me]) bestOf[me] = (float)d;
      if (d < mine[me].need) continue;
      Share s;
      memcpy(s.id, mine[me].id, sizeof s.id);
      memcpy(s.timeHex, mine[me].timeHex, sizeof s.timeHex);
      memcpy(s.extra2, mine[me].extra2, sizeof s.extra2);
      s.nonce = nonce;
      s.difficulty = d;
      xQueueSend(found, &s, 0);
    }
    done[me] += 4096;
    vTaskDelay(1);                     // lets the rest of the board breathe
  }
}

void dropPool(int why) {
  pool.stop();
  stopWork();
  haveJob = authorized = false;
  lineLen = 0;
  lineTooLong = false;
  mode = why;
  retryAt = upSeconds() + (why == REFUSED ? 600 : wait);
  if (wait < 120) wait *= 2;
}

void say(const char *text) {
  pool.print(text);
  pool.print('\n');
}

void connectPool() {
  mode = CONNECTING;
  terms = miner::Pool();
  if (!pool.connect(poolHost.c_str(), poolPort, 8000)) return dropPool(NO_POOL);
  pool.setNoDelay(true);
  heardAt = upSeconds();
  say("{\"id\":1,\"method\":\"mining.subscribe\",\"params\":[\"LuckMiner/0.1\"]}");
}

void sendShare(const Share &s) {
  char extra[miner::MAX_EXTRA * 2 + 1], out[320];
  miner::hex(s.extra2, terms.extra2Len, extra);
  snprintf(out, sizeof out, "{\"id\":%lu,\"method\":\"mining.submit\",\"params\":[\"%s.%s\",\"%s\",\"%s\",\"%s\",\"%08lx\"]}",
           (unsigned long)nextId++, address.c_str(), WORKER_NAME, s.id, extra, s.timeHex, (unsigned long)s.nonce);
  say(out);
  if (network > 0 && s.difficulty >= network) {
    blocks++;
    Serial.println("\n*** This try is good enough for a whole block. It has been sent to the pool. ***\n");
  }
}

// One line from the pool: new work, a new difficulty, or the answer to something we sent.
void poolLine() {
  if (!doc.read(line, lineLen)) return;
  const int method = doc.find(0, "method");
  if (method >= 0) {
    if (doc.is(method, "mining.notify")) {
      if (!miner::readNotify(doc, job)) { skipped++; return; }
      haveJob = true;
      jobs++;
      jobAt = upSeconds();
      extraCount++;
      network = miner::networkDifficulty(job.bits);
      if (authorized) { giveWork(); mode = WORKING; wait = 5; }
    } else if (doc.is(method, "mining.set_difficulty")) {
      if (miner::readDifficulty(doc, terms) && haveJob && authorized) giveWork();
    }
    return;
  }
  const uint32_t id = (uint32_t)doc.number(doc.find(0, "id"));
  const int result = doc.find(0, "result");
  if (id == 1) {
    if (!miner::readSubscribe(doc, terms)) return dropPool(NO_POOL);
    char out[220];
    snprintf(out, sizeof out, "{\"id\":2,\"method\":\"mining.authorize\",\"params\":[\"%s.%s\",\"x\"]}", address.c_str(), WORKER_NAME);
    say(out);
    snprintf(out, sizeof out, "{\"id\":3,\"method\":\"mining.suggest_difficulty\",\"params\":[%g]}", (double)ASK_DIFFICULTY);
    say(out);
  } else if (id == 2) {
    if (!doc.is(result, "true")) {
      Serial.println("The pool refused the address. Check it, or try another pool.");
      return dropPool(REFUSED);
    }
    authorized = true;
    if (haveJob) { giveWork(); mode = WORKING; wait = 5; }
  } else if (id >= 100) {
    if (doc.is(result, "true")) {
      accepted++;
      showUntil = millis() + 60;
    } else {
      rejected++;
    }
  }
}

void poolWork() {
  const uint32_t now = upSeconds();
  if (WiFi.status() != WL_CONNECTED) {
    if (pool.connected() || haveWork) dropPool(NO_WIFI);
    mode = NO_WIFI;
    return;
  }
  if (!address.length()) { mode = NO_ADDRESS; return; }
  if (!pool.connected()) {
    if (mode == WORKING || mode == CONNECTING) dropPool(NO_POOL);
    else if (mode == NO_WIFI || mode == NO_ADDRESS) { mode = NO_POOL; retryAt = 0; }
    if (now >= retryAt) connectPool();
    return;
  }
  if (now - heardAt > 600) return dropPool(NO_POOL);          // ten minutes of silence: start again
  int budget = 4096;
  while (pool.available() && budget--) {
    const char c = pool.read();
    heardAt = now;
    if (c == '\n') {
      if (lineTooLong) skipped++;
      else poolLine();
      lineLen = 0;
      lineTooLong = false;
    } else if (lineLen < sizeof line - 1) {
      line[lineLen++] = c;
    } else {
      lineTooLong = true;
    }
  }
  Share s;
  while (pool.connected() && xQueueReceive(found, &s, 0) == pdTRUE) sendShare(s);
}

String stateJson() {
  const float best = bestOf[0] > bestOf[1] ? bestOf[0] : bestOf[1];
  char b[520];
  snprintf(b, sizeof b,
           "{\"mode\":%d,\"rate\":%.0f,\"tries\":%.0f,\"accepted\":%lu,\"rejected\":%lu,\"best\":%.6g,\"need\":%.6g,\"network\":%.6g,"
           "\"up\":%lu,\"jobs\":%lu,\"since\":%lu,\"blocks\":%lu,\"pool\":\"%s:%u\",\"address\":\"%s\",\"worker\":\"%s\"}",
           mode, rate, tries, (unsigned long)accepted, (unsigned long)rejected, (double)best, terms.difficulty, network, (unsigned long)upSeconds(),
           (unsigned long)jobs, (unsigned long)(jobs ? upSeconds() - jobAt : 0), (unsigned long)blocks, poolHost.c_str(), (unsigned)poolPort, address.c_str(), WORKER_NAME);
  return b;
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

static bool hostOk(const String &h) {
  if (!h.length() || h.length() > 63) return false;
  for (size_t i = 0; i < h.length(); i++) {
    const char c = h[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
  }
  return true;
}

void usbCommand(String c) {
  c.trim();
  if (c == "status") {
    static const char *words[] = {"waiting for Wi-Fi", "no Bitcoin address yet. Send: address and your address", "asking the pool for work", "mining", "the pool refused the address", "no answer from the pool, trying again soon"};
    if (!wifiName.length()) Serial.println("Wi-Fi: not set. Send \"wifi\" to set it.");
    else if (WiFi.status() == WL_CONNECTED) Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://luckminer.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
    else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("now: %s\naddress: %s\npool: %s:%u\n", words[mode], address.length() ? address.c_str() : "none", poolHost.c_str(), (unsigned)poolPort);
    Serial.printf("speed: %.0f tries a second\nshares: %lu taken, %lu refused\n", rate, (unsigned long)accepted, (unsigned long)rejected);
    if (network > 0 && rate > 0) Serial.printf("one block would take this board about %.3g years on average\n", miner::secondsPerBlock(network, rate) / 31557600.0);
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c.startsWith("address")) {
    String a = c.substring(7);
    a.trim();
    if (!a.length()) {
      prefs.remove("btc");
      address = "";
      dropPool(NO_ADDRESS);
      Serial.println("The address is removed. The board has stopped mining.");
    } else if (!miner::addressOk(a.c_str())) {
      Serial.println("Not saved. That is not a Bitcoin address, or it has a typing mistake. It starts with 1, 3 or bc1.");
      Serial.println("Give an address only. Never type a private key or seed words, here or anywhere else.");
    } else {
      prefs.putString("btc", a);
      address = a;
      dropPool(NO_POOL);
      retryAt = 0;
      Serial.println("Saved. Read it once more, letter by letter: a prize would go to this address and to nobody else.");
    }
  } else if (c.startsWith("pool ")) {
    String rest = c.substring(5);
    rest.trim();
    const int space = rest.indexOf(' ');
    const String host = space < 0 ? rest : rest.substring(0, space);
    const long port = space < 0 ? 0 : rest.substring(space + 1).toInt();
    if (!hostOk(host) || port < 1 || port > 65535) {
      Serial.println("Not saved. Give the name and the port, like this: pool public-pool.io 21496");
    } else {
      prefs.putString("host", host);
      prefs.putUShort("port", (uint16_t)port);
      poolHost = host;
      poolPort = (uint16_t)port;
      dropPool(NO_POOL);
      retryAt = 0;
      Serial.println("Saved.");
    }
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | address your-bitcoin-address | pool host port | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("luckminer", false);
  wifiName = prefs.getString("ssid", "");
  address = prefs.getString("btc", "");
  if (!miner::addressOk(address.c_str())) address = "";
  poolHost = prefs.getString("host", POOL_HOST);
  poolPort = prefs.getUShort("port", POOL_PORT);
  if (!hostOk(poolHost)) poolHost = POOL_HOST;

  lock = xSemaphoreCreateMutex();
  found = xQueueCreate(8, sizeof(Share));
  xTaskCreatePinnedToCore(hashTask, "hash1", 6144, (void *)0, 1, nullptr, 1);
  if (HASH_ON_BOTH_CORES) xTaskCreatePinnedToCore(hashTask, "hash0", 6144, (void *)1, 1, nullptr, 0);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("luckminer");
  if (wifiName.length()) WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
  if (MDNS.begin("luckminer")) MDNS.addService("http", "tcp", 80);
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.begin();
  Serial.println("\nLuck Miner. Send \"status\" to see more.");
}

void loop() {
  static String typed;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') { usbCommand(typed); typed = ""; }
    else if (c != '\r' && typed.length() < 200) typed += c;
  }
  server.handleClient();
  poolWork();

  static uint32_t measuredAt = 0, before = 0;
  const uint32_t now = millis();
  if (now - measuredAt >= 5000) {
    const uint32_t total = done[0] + done[1], fresh = total - before;
    const double speed = fresh * 1000.0 / (now - measuredAt);
    rate = rate > 0 && speed > 0 ? rate * 0.7 + speed * 0.3 : speed;
    tries += fresh;
    before = total;
    measuredAt = now;
  }
  const bool blink = WiFi.status() != WL_CONNECTED && (now / 500) % 2;
  digitalWrite(PIN_LED, blink || (int32_t)(showUntil - now) > 0 ? HIGH : LOW);
  delay(2);
}
