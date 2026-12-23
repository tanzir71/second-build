// Ad Stop: an ESP32 that answers the DNS questions of your home. Names of advertising and tracking services
// get the answer "0.0.0.0". Every other question goes to a DNS service, and the answer goes back to the device.
// Arduino IDE: add "esp32 by Espressif" in Boards Manager, pick "ESP32 Dev Module". No other library.
// Leave Partition Scheme at "Default 4MB with spiffs": the big list is kept in the part called spiffs.
//
// The rules are in block_logic.h, with no Arduino in them. They are checked on a computer, and a program for the
// computer runs the same rules with real network packets. NOT YET RUN ON A REAL BOARD.
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_netif.h>
#include <esp_partition.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <lwip/sockets.h>
#include <time.h>

#include "config.h"
#include "block_logic.h"
#include "built_in.h"
#include "page.h"

void pumpDns();

// The flash area for the big list. Nothing else in this program uses it.
struct FlashArea {
  const esp_partition_t *part = nullptr;
  uint32_t bytes() const { return part ? part->size : 0; }
  uint32_t look(uint32_t at) const {
    uint32_t v = 0xFFFFFFFF;
    if (part) esp_partition_read(part, at, &v, 4);
    return v;
  }
  bool put(uint32_t at, uint32_t v) { return part && esp_partition_write(part, at, &v, 4) == ESP_OK; }
  bool wipe(uint32_t from, uint32_t n) {         // in pieces, and names are answered between the pieces
    for (uint32_t done = 0; done < n;) {
      const uint32_t piece = n - done < 65536 ? n - done : 65536;
      if (!part || esp_partition_erase_range(part, from + done, piece) != ESP_OK) return false;
      done += piece;
      pumpDns();
    }
    return true;
  }
};

// The two network ports: one that the home asks on, and one of our own for asking the DNS services.
struct BoardNet {
  int home = -1, out = -1;
  sockaddr_in service[2];
  void toDevice(uint32_t ip, uint16_t port, const uint8_t *d, int n) {
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = htonl(ip);
    to.sin_port = htons(port);
    sendto(home, d, n, 0, (sockaddr *)&to, sizeof to);
  }
  void toService(uint8_t via, const uint8_t *d, int n) { sendto(out, d, n, 0, (sockaddr *)&service[via], sizeof service[via]); }
  uint16_t random16() { return (uint16_t)esp_random(); }
};

Preferences prefs;
WebServer server(80);
FlashArea flash;
adstop::BigList<FlashArea> big(flash);
BoardNet net;
adstop::Server<BoardNet, adstop::BigList<FlashArea>> dns(net, big);
char allowed[MINE_ROOM], stopped[MINE_ROOM];     // your own two lists, one name on a line
uint8_t serviceIp[2][4];
String wifiName, key, listUrl, loadNote, oldIp;
uint32_t pausedUntil = 0, strangers = 0, joinedAt = 0;
bool wantLoad = false, joined = false;

static uint32_t upSeconds() { return (uint32_t)(esp_timer_get_time() / 1000000); }
static uint32_t timeNow() {
  const uint32_t t = (uint32_t)time(nullptr);
  return t >= 1700000000 ? t : 0;
}
static uint32_t pausedLeft() {
  const uint32_t up = upSeconds();
  return pausedUntil > up ? pausedUntil - up : 0;
}

// ---------------------------------------------------------------- DNS

void setService(int i, const uint8_t ip[4]) {
  memcpy(serviceIp[i], ip, 4);
  net.service[i] = sockaddr_in{};
  net.service[i].sin_family = AF_INET;
  memcpy(&net.service[i].sin_addr.s_addr, ip, 4);
  net.service[i].sin_port = htons(53);
}
String serviceText(int i) { return IPAddress(serviceIp[i][0], serviceIp[i][1], serviceIp[i][2], serviceIp[i][3]).toString(); }

bool openPorts() {
  net.home = socket(AF_INET, SOCK_DGRAM, 0);
  net.out = socket(AF_INET, SOCK_DGRAM, 0);
  if (net.home < 0 || net.out < 0) return false;
  sockaddr_in me = {};
  me.sin_family = AF_INET;
  me.sin_addr.s_addr = htonl(INADDR_ANY);
  me.sin_port = htons(53);
  if (bind(net.home, (sockaddr *)&me, sizeof me) != 0) return false;
  me.sin_port = htons((uint16_t)(20000 + esp_random() % 40000));
  return bind(net.out, (sockaddr *)&me, sizeof me) == 0;
}

// Takes what has arrived and deals with it. It never waits. Long jobs call it too, so names keep being answered.
void pumpDns() {
  static uint8_t packet[adstop::MAX_PACKET + 64];
  if (net.home < 0 || net.out < 0) return;
  dns.paused = pausedLeft() > 0;
  sockaddr_in from;
  socklen_t len;
  for (int k = 0; k < 12; k++) {
    len = sizeof from;
    const int n = recvfrom(net.home, packet, sizeof packet, MSG_DONTWAIT, (sockaddr *)&from, &len);
    if (n <= 0) break;
    dns.fromDevice(packet, n, ntohl(from.sin_addr.s_addr), ntohs(from.sin_port), millis());
  }
  for (int k = 0; k < 12; k++) {
    len = sizeof from;
    const int n = recvfrom(net.out, packet, sizeof packet, MSG_DONTWAIT, (sockaddr *)&from, &len);
    if (n <= 0) break;
    int via = -1;                                // an answer counts only when it comes from the address and port we asked
    for (int i = 0; i < 2; i++)
      if (from.sin_addr.s_addr == net.service[i].sin_addr.s_addr && from.sin_port == net.service[i].sin_port) via = i;
    if (via >= 0) dns.fromService(packet, n, (uint8_t)via);
    else strangers++;
  }
  dns.tick(millis());
}

// The board itself must not ask itself for names: it would wait for its own answer. Its own questions,
// for the clock and for the list, go straight to the DNS services.
void ownResolver() {
  esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  if (!sta) return;
  for (int i = 0; i < 2; i++) {
    esp_netif_dns_info_t d = {};
    d.ip.type = ESP_IPADDR_TYPE_V4;
    memcpy(&d.ip.u_addr.ip4.addr, serviceIp[i], 4);
    esp_netif_set_dns_info(sta, i ? ESP_NETIF_DNS_BACKUP : ESP_NETIF_DNS_MAIN, &d);
  }
}

// ---------------------------------------------------------------- fetching the big list

struct Load {
  bool on = false, chunked = false, tried = false;
  int left = -1;                                 // bytes still to come, or -1 when the server did not say
  uint32_t lastData = 0, lines = 0, tooMany = 0, lastTry = 0;
  WiFiClientSecure tls;
  WiFiClient tcp;
  HTTPClient http;
  WiFiClient *in = nullptr;
  adstop::Unchunk pieces;
  adstop::Lines<> cut;
} load;

void takeLine(const char *line) {
  load.lines++;
  adstop::listLine(line, [](const char *name) {
    if (big.add(name) < 0) load.tooMany++;
  });
}
void takeBody(const uint8_t *d, int n) { load.cut.feed(d, n, takeLine); }

// `whole` says that the list came to its end. Only then, and only with enough names, does it take over.
void endLoad(bool whole, const char *why) {
  if (whole) load.cut.end(takeLine);
  const uint32_t got = big.loaded();
  bool ok = false;
  if (whole && got >= LIST_AT_LEAST) ok = big.finishLoad(timeNow());
  else big.stopLoad();
  load.http.end();
  load.on = false;
  const char *old = big.ready() && !ok ? " The old list stays in use." : "";
  if (ok) loadNote = load.tooMany ? String(load.tooMany) + " names of the list did not fit." : String();
  else if (whole && got < LIST_AT_LEAST) loadNote = String("That address gave ") + got + " names. That is not a list." + old;
  else if (whole) loadNote = String("The flash did not take the list.") + old;
  else loadNote = String(why) + old;
  Serial.printf("list: %lu names from %lu lines. %s\n", (unsigned long)got, (unsigned long)load.lines, ok ? "In use." : loadNote.c_str());
}

// Asks for the list. The first seconds, until the address answers, names have to wait. After that the list comes
// in small pieces between the questions.
void beginLoad() {
  load.tried = true;
  load.lastTry = upSeconds();
  if (!big.room()) { loadNote = "No room for the big list. Set Partition Scheme to Default 4MB with spiffs."; return; }
  if (WiFi.status() != WL_CONNECTED) { loadNote = "No Wi-Fi, so no list."; return; }
  ownResolver();
  load.http.setConnectTimeout(8000);
  load.http.setTimeout(8000);
  load.http.setReuse(false);
  load.http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  bool begun;
  if (listUrl.startsWith("https://")) {
    load.tls.setInsecure();                      // it does not check who it talks to. The guide says what that means
    begun = load.http.begin(load.tls, listUrl);
  } else {
    begun = load.http.begin(load.tcp, listUrl);
  }
  static const char *want[] = {"Transfer-Encoding"};
  load.http.collectHeaders(want, 1);
  const int code = begun ? load.http.GET() : -1;
  if (code != 200) {
    load.http.end();
    loadNote = code < 0 ? String("No answer from the address of the list.") : String("The address of the list answered ") + code + ".";
    if (big.ready()) loadNote += " The old list stays in use.";
    return;
  }
  String how = load.http.header("Transfer-Encoding");
  how.toLowerCase();
  load.chunked = how.indexOf("chunked") >= 0;
  load.left = load.chunked ? -1 : load.http.getSize();
  if (!big.startLoad()) { load.http.end(); loadNote = "The flash could not be made empty."; return; }
  load.pieces = adstop::Unchunk();
  load.cut = adstop::Lines<>();
  load.lines = load.tooMany = 0;
  load.in = load.http.getStreamPtr();
  load.lastData = millis();
  load.on = true;
  loadNote = "";
}

void stepLoad() {
  static uint8_t buf[1024];
  if (!load.on) return;
  const int there = load.in->available();
  if (there > 0) {
    int want = there < (int)sizeof buf ? there : (int)sizeof buf;
    if (load.left >= 0 && want > load.left) want = load.left;
    const int n = want ? load.in->read(buf, want) : 0;
    if (n > 0) {
      load.lastData = millis();
      if (load.chunked) {
        if (!load.pieces.feed(buf, n, takeBody)) return endLoad(false, "The list came in broken pieces.");
      } else {
        takeBody(buf, n);
        if (load.left >= 0) load.left -= n;
      }
    }
  }
  if (load.chunked ? load.pieces.done() : load.left == 0) return endLoad(true, "");
  // A server that gave no length ends the list by hanging up. Then we cannot tell a whole list from half of one.
  if (there <= 0 && !load.in->connected()) return endLoad(!load.chunked && load.left < 0, "The download stopped half way.");
  if (millis() - load.lastData > 20000) endLoad(false, "The download stood still for 20 seconds.");
}

// ---------------------------------------------------------------- the page

void addNames(String &s, const char *list) {     // a list kept as text, as ["a","b"]
  s += '[';
  bool first = true;
  for (const char *t = list; *t;) {
    const char *e = strchr(t, '\n');
    const size_t l = e ? (size_t)(e - t) : strlen(t);
    if (l) {
      if (!first) s += ',';
      first = false;
      s += '"';
      s.concat(t, l);
      s += '"';
    }
    if (!e) break;
    t = e + 1;
  }
  s += ']';
}

// Open to everyone on your Wi-Fi: numbers only, no names.
String stateJson() {
  String s;
  s.reserve(1100);
  s += "{\"up\":";
  s += upSeconds();
  s += ",\"now\":";
  s += timeNow();
  s += ",\"ip\":\"";
  s += WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String();
  s += "\",\"was\":\"";
  s += oldIp;
  s += "\",\"paused\":";
  s += pausedLeft();
  s += ",\"asked\":";
  s += dns.counts.asked;
  s += ",\"stopped\":";
  s += dns.counts.stopped;
  s += ",\"hours\":[";
  for (int i = 0; i < 24; i++) {
    if (i) s += ',';
    s += '[';
    s += dns.counts.askedIn(i);
    s += ',';
    s += dns.counts.stoppedIn(i);
    s += ']';
  }
  s += "],\"list\":{\"names\":";
  s += big.count();
  s += ",\"when\":";
  s += big.when();
  s += ",\"room\":";
  s += big.room();
  s += ",\"busy\":";
  s += load.on ? "true" : "false";
  s += ",\"loaded\":";
  s += load.on ? big.loaded() : 0;
  s += ",\"note\":\"";
  s += loadNote;
  s += "\",\"url\":\"";
  s += listUrl;
  s += "\"},\"short\":";
  s += adstop::countNames(adstop::SHORT_LIST);
  s += ",\"dns\":[\"";
  s += serviceText(0);
  s += "\",\"";
  s += serviceText(1);
  s += "\"],\"using\":";
  s += dns.choice.now;
  s += ",\"unanswered\":";
  s += dns.unanswered;
  s += ",\"keep\":";
  s += dns.keepNames ? "true" : "false";
  s += ",\"mine\":[";
  s += adstop::countNames(allowed);
  s += ',';
  s += adstop::countNames(stopped);
  s += "]}";
  return s;
}

// Only with the key: the last names, and your own lists.
String mineJson() {
  String s;
  s.reserve(3200 + strlen(allowed) + strlen(stopped));
  for (int k = 0; k < 2; k++) {
    const adstop::Recent<> &r = k ? dns.lastPassed : dns.lastStopped;
    s += k ? ",\"passed\":[" : "{\"stopped\":[";
    for (int i = 0; i < r.size(); i++) {
      if (i) s += ',';
      s += "[\"";
      s += r.at(i);
      s += "\",";
      s += r.why(i);
      s += r.complete(i) ? ",1]" : ",0]";
    }
    s += ']';
  }
  s += ",\"allow\":";
  addNames(s, allowed);
  s += ",\"stop\":";
  addNames(s, stopped);
  s += '}';
  return s;
}

bool keyOk() {
  if (server.arg("key") == key) return true;
  server.send(403, "text/plain", "Wrong key. The board shows its key over USB when you send: status");
  return false;
}

// The name that came from the page, made tidy. People paste whole addresses, so "https://" and a path are cut off.
bool nameFromPage(char *out) {
  String n = server.arg("name");
  n.trim();
  if (n.startsWith("https://")) n.remove(0, 8);
  else if (n.startsWith("http://")) n.remove(0, 7);
  const int slash = n.indexOf('/');
  if (slash >= 0) n.remove(slash);
  if (!n.length() || n.length() > adstop::MAX_NAME || n.indexOf(' ') >= 0) return false;
  return adstop::tidy(n.c_str(), out) && adstop::worthListing(out);
}

void changeList(bool allowList) {
  if (!keyOk()) return;
  char name[adstop::MAX_NAME + 1];
  if (!nameFromPage(name)) return server.send(400, "text/plain", "Give a name like ads.example.com");
  char *mine = allowList ? allowed : stopped, *other = allowList ? stopped : allowed;
  if (server.arg("on") == "0") {
    if (!adstop::removeName(mine, name)) return server.send(400, "text/plain", "That name is not on the list.");
  } else {
    if (adstop::lineOf(mine, name)) return server.send(200, "text/plain", "It was on the list already.");
    if (!adstop::addName(mine, MINE_ROOM, name)) return server.send(400, "text/plain", "The list is full. Remove a name first.");
    adstop::removeName(other, name);
  }
  prefs.putString("allow", allowed);
  prefs.putString("stop", stopped);
  server.send(200, "text/plain", server.arg("on") == "0" ? "Removed." : allowList ? "Allowed from now on. A device may remember the old answer for a minute." : "Stopped from now on. A device may remember the old answer for a while.");
}

bool goodUrl(const String &u) {
  if (u.length() < 12 || u.length() > 200 || !(u.startsWith("http://") || u.startsWith("https://"))) return false;
  for (size_t i = 0; i < u.length(); i++) {
    const char c = u[i];
    if (c <= ' ' || c > '~' || c == '"' || c == '\\' || c == '<' || c == '>') return false;
  }
  return true;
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
    else if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("Wi-Fi: joined \"%s\". Page: http://%s or http://adstop.local\n", wifiName.c_str(), WiFi.localIP().toString().c_str());
      Serial.printf("The DNS server for your devices: %s\n", WiFi.localIP().toString().c_str());
    } else Serial.printf("Wi-Fi: NOT joined to \"%s\"\n", wifiName.c_str());
    Serial.printf("key for changes: %s\n", key.c_str());
    Serial.printf("short list: %d names. big list: %lu names%s\n", adstop::countNames(adstop::SHORT_LIST), (unsigned long)big.count(), load.on ? ", a new one is coming in" : "");
    if (loadNote.length()) Serial.println(loadNote);
    Serial.printf("asked: %lu, stopped: %lu, no answer: %lu\n", (unsigned long)dns.counts.asked, (unsigned long)dns.counts.stopped, (unsigned long)dns.unanswered);
    Serial.printf("not understood: %lu, answers from a stranger: %lu\n", (unsigned long)dns.unread, (unsigned long)strangers);
    Serial.printf("DNS services: %s and %s. In use: %s\n", serviceText(0).c_str(), serviceText(1).c_str(), serviceText(dns.choice.now).c_str());
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Home Wi-Fi name:"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Starting again.");
    delay(200);
    ESP.restart();
  } else if (c == "load") {
    wantLoad = true;
    Serial.println("Fetching the list. Send \"status\" in a minute.");
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | load | restart");
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(115200);
  prefs.begin("adstop", false);
  key = prefs.getString("key", "");
  if (key.length() != 6) {                       // made once, on the first start
    char k[7];
    snprintf(k, sizeof k, "%06lu", (unsigned long)(esp_random() % 1000000));
    key = k;
    prefs.putString("key", key);
  }
  prefs.getString("allow", allowed, sizeof allowed);
  prefs.getString("stop", stopped, sizeof stopped);
  listUrl = prefs.getString("url", LIST_URL);
  if (!goodUrl(listUrl)) listUrl = LIST_URL;
  dns.allowed = allowed;
  dns.stopped = stopped;
  dns.shortList = adstop::SHORT_LIST;
  dns.askFirst = KEEP_BROWSERS_HERE;
  dns.keepNames = prefs.getBool("keep", true);
  const char *standard[2] = {DNS_ONE, DNS_TWO};
  for (int i = 0; i < 2; i++) {
    uint8_t ip[4] = {0, 0, 0, 0};
    if (!adstop::readIp(prefs.getString(i ? "dns2" : "dns1", standard[i]).c_str(), ip)) adstop::readIp(standard[i], ip);
    setService(i, ip);
  }
  flash.part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  big.begin();

  wifiName = prefs.getString("ssid", "");
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("adstop");
  if (wifiName.length()) {
    WiFi.begin(wifiName.c_str(), prefs.getString("pass", "").c_str());
    configTime(0, 0, "pool.ntp.org", "time.google.com");
  }
  if (!openPorts()) Serial.println("The DNS port could not be opened.");
  if (MDNS.begin("adstop")) MDNS.addService("http", "tcp", 80);

  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", [] { server.send(200, "application/json", stateJson()); });
  server.on("/api/mine", HTTP_POST, [] {
    if (keyOk()) server.send(200, "application/json", mineJson());
  });
  server.on("/api/pause", HTTP_POST, [] {
    if (!keyOk()) return;
    const long minutes = constrain(server.arg("minutes").toInt(), 0L, 1440L);
    pausedUntil = minutes ? upSeconds() + (uint32_t)minutes * 60 : 0;
    server.send(200, "text/plain", minutes ? String("Nothing is stopped for ") + minutes + " minutes. A device may remember a stopped name for one more minute." : String("Stopping again."));
  });
  server.on("/api/allow", HTTP_POST, [] { changeList(true); });
  server.on("/api/stop", HTTP_POST, [] { changeList(false); });
  server.on("/api/test", HTTP_POST, [] {
    char name[adstop::MAX_NAME + 1];
    if (!nameFromPage(name)) return server.send(400, "text/plain", "Give a name like ads.example.com");
    server.send(200, "text/plain", String(name) + ". " + adstop::whyText(adstop::decide(name, allowed, stopped, adstop::SHORT_LIST, big, pausedLeft() > 0, dns.askFirst)));
  });
  server.on("/api/dns", HTTP_POST, [] {
    if (!keyOk()) return;
    uint8_t one[4], two[4], self[4] = {0, 0, 0, 0};
    const IPAddress me = WiFi.localIP();
    for (int i = 0; i < 4; i++) self[i] = me[i];
    String a = server.arg("one"), b = server.arg("two");
    a.trim();
    b.trim();
    if (!adstop::readIp(a.c_str(), one) || !adstop::readIp(b.c_str(), two) || !adstop::usableService(one, self) || !adstop::usableService(two, self) || !memcmp(one, two, 4))
      return server.send(400, "text/plain", "Give two different addresses like 9.9.9.9. Not the address of this board.");
    setService(0, one);
    setService(1, two);
    prefs.putString("dns1", a);
    prefs.putString("dns2", b);
    dns.choice = adstop::Choice();
    ownResolver();
    server.send(200, "text/plain", "Saved. Questions go to " + a + " from now on.");
  });
  server.on("/api/list", HTTP_POST, [] {
    if (!keyOk()) return;
    String u = server.arg("url");
    u.trim();
    if (u.length()) {
      if (!goodUrl(u)) return server.send(400, "text/plain", "The address of a list starts with http:// or https://");
      listUrl = u;
      prefs.putString("url", u);
    }
    if (load.on) return server.send(200, "text/plain", "A list is coming in already.");
    wantLoad = true;
    server.send(200, "text/plain", "Fetching the list. It takes about a minute. The old one works until the new one is complete.");
  });
  server.on("/api/keep", HTTP_POST, [] {
    if (!keyOk()) return;
    dns.keepNames = server.arg("on") == "1";
    prefs.putBool("keep", dns.keepNames);
    if (!dns.keepNames) { dns.lastStopped.clear(); dns.lastPassed.clear(); }
    server.send(200, "text/plain", dns.keepNames ? "The last names are kept in memory, until the board starts again." : "No names are kept. The ones it had are gone.");
  });
  server.begin();
  Serial.printf("\nAd Stop. Short list: %d names. Big list: %lu names.\nSend \"status\" to see more.\n", adstop::countNames(adstop::SHORT_LIST), (unsigned long)big.count());
}

void loop() {
  pumpDns();
  server.handleClient();
  stepLoad();

  static uint32_t lastTick = 0, lastJoin = 0, lastResolver = 0;
  const uint32_t up = upSeconds();
  if (up != lastTick) {                          // once a second
    lastTick = up;
    dns.counts.roll(up / 3600);
    const bool wifi = WiFi.status() == WL_CONNECTED;
    if (wifi && !joined) {                       // just joined
      joinedAt = up;
      ownResolver();
      const String now = WiFi.localIP().toString(), before = prefs.getString("ip", "");
      if (before.length() && before != now) oldIp = before;      // the page warns: devices still ask the old address
      if (before != now) prefs.putString("ip", now);
    }
    joined = wifi;
    if (wifi && up - lastResolver >= 60) {       // the router may have put its own choice back
      lastResolver = up;
      ownResolver();
    }
    if (wifi && !load.on && !wantLoad) {
      const uint32_t since = load.tried ? up - load.lastTry : 0xFFFFFFFF, now = timeNow();
      if (!big.ready()) wantLoad = up - joinedAt >= 20 && since >= 1800;
      else if (LIST_EVERY_DAYS && now && (!big.when() || now - big.when() > LIST_EVERY_DAYS * 86400UL)) wantLoad = up - joinedAt >= 60 && since >= 6 * 3600;
    }
    // Off: all is well. Blinking: no Wi-Fi. On: the big list is not at work (paused, not there yet, or coming in).
    digitalWrite(PIN_LED, !wifi ? (up & 1) : (pausedLeft() > 0 || !big.ready() || load.on));
    if (wifiName.length() && !wifi && millis() - lastJoin > 30000) {
      lastJoin = millis();
      WiFi.reconnect();
    }
  }
  if (wantLoad && !load.on) {
    wantLoad = false;
    beginLoad();
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(load.on ? 1 : 2);
}
