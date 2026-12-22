/*
  Ask Box: a child holds the button, asks a question, and hears an answer.
  Board: ESP32-S3-DevKitC-1 N16R8 ("ESP32S3 Dev Module"). Core: esp32 3.3 by Espressif. No extra libraries.
  Tools menu: Flash 16MB, PSRAM "OPI PSRAM", Partition "16M Flash (3MB APP/9.9MB FATFS)".
  MIT licence. Compiled, and the sound code is tested. NOT YET TESTED ON A REAL BOX.

  The answers come from the helper program on a computer at home (see ../../helper).
  This box holds no AI key and never talks to the internet.
*/
#include <ESP_I2S.h>
#include <FFat.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>

#include "config.h"
#include "page.h"
#include "wav.h"

Preferences prefs;
WebServer server(80);
int16_t *sound = nullptr;            // the question, in PSRAM. Wiped after every use
const size_t MAX_SAMPLES = MAX_SECONDS * 16000;
String pin, helperUrl, helperKey;
bool jarOn = false;
int volume = 60;

enum Light { OFF, THINKING, SAVED, PROBLEM };
void light(Light l) {
  static const uint8_t c[][3] = {{0, 0, 0}, {0, 0, 24}, {0, 20, 0}, {24, 6, 0}};
  rgbLedWrite(PIN_RGB, c[l][0], c[l][1], c[l][2]);
}

bool pressed() { return digitalRead(PIN_MIC_POWER) == HIGH; }

// ---- loudspeaker -------------------------------------------------------------------

I2SClass amp;

bool ampStart(uint32_t rate) {
  amp.setPins(PIN_AMP_BCLK, PIN_AMP_LRC, PIN_AMP_DIN);
  if (!amp.begin(I2S_MODE_STD, rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
  digitalWrite(PIN_AMP_ON, HIGH);
  return true;
}

void ampStop() {
  int16_t quiet[256] = {};
  for (int i = 0; i < 16; i++) amp.write((uint8_t *)quiet, sizeof quiet);
  digitalWrite(PIN_AMP_ON, LOW);
  amp.end();
}

void ampSamples(const int16_t *s, size_t n) {   // mono in, both sides out
  int16_t two[256];
  while (n) {
    const size_t k = n < 128 ? n : 128;
    for (size_t i = 0; i < k; i++) two[2 * i] = two[2 * i + 1] = (int16_t)((int32_t)s[i] * volume / 100);
    amp.write((uint8_t *)two, k * 4);
    s += k;
    n -= k;
  }
}

// Short tunes instead of words, so they work in every language.
void tune(std::initializer_list<int> notes) {
  if (!ampStart(16000)) return;
  int16_t b[160];
  for (int hz : notes) {
    for (int t = 0; t < 14; t++) {              // 14 x 10 ms
      for (int i = 0; i < 160; i++) {
        const int at = t * 160 + i;
        const float fade = fminf(1.0f, fminf(at / 160.0f, (2240 - at) / 800.0f));
        b[i] = (int16_t)(7000 * fade * sinf(2 * (float)M_PI * hz * at / 16000));
      }
      ampSamples(b, 160);
    }
  }
  ampStop();
}
void tuneSaved() { tune({523, 659, 784}); }      // up: kept for a parent
void tuneNotNow() { tune({523, 440}); }          // two down: not now
void tuneProblem() { tune({330, 330, 262}); }    // low: something is wrong

// ---- microphone --------------------------------------------------------------------

// Records while the button is held. The button also carries the microphone's power,
// so with the button up there is no supply for it to listen with.
size_t record() {
  I2SClass mic;
  mic.setPins(PIN_MIC_SCK, PIN_MIC_WS, -1, PIN_MIC_SD);
  if (!mic.begin(I2S_MODE_STD, 48000, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) return 0;
  MicFilter filter;
  size_t n = 0;
  int32_t raw[240];
  int skip = 48000 / 10;                         // the microphone needs 85 ms to wake up
  while (pressed() && n < MAX_SAMPLES) {
    const size_t got = mic.readBytes((char *)raw, sizeof raw) / 4;
    for (size_t i = 0; i < got && n < MAX_SAMPLES; i++) {
      if (skip > 0) { skip--; continue; }
      if (filter.push(raw[i], &sound[n])) n++;
    }
  }
  mic.end();
  // Leave the wires dead, so they cannot feed the microphone through its data pins.
  for (int p : {PIN_MIC_SCK, PIN_MIC_WS, PIN_MIC_SD}) pinMode(p, INPUT_PULLDOWN);
  return n;
}

// ---- the jar: questions kept for a parent --------------------------------------------

int jarCount(int *next = nullptr) {
  int count = 0, high = 0;
  File dir = FFat.open("/jar");
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    count++;
    high = max(high, (int)String(f.name()).toInt());
  }
  if (next) *next = high + 1;
  return count;
}

bool jarSave(size_t n) {
  int next;
  if (jarCount(&next) >= JAR_MAX) return false;
  File f = FFat.open("/jar/" + String(next) + ".wav", "w");
  if (!f) return false;
  uint8_t h[44];
  wavHeader(h, 16000, n * 2);
  const bool ok = f.write(h, 44) == 44 && f.write((uint8_t *)sound, n * 2) == n * 2;
  f.close();
  if (!ok) FFat.remove("/jar/" + String(next) + ".wav");
  return ok;
}

// ---- asking the helper -----------------------------------------------------------------

void play(WiFiClient *in, int size) {
  uint8_t head[512];
  const size_t got = in->readBytes(head, min(size, (int)sizeof head));
  WavInfo w;
  if (!wavParse(head, got, w) || w.channels != 1) return tuneProblem();
  if (!ampStart(w.rate)) return;
  size_t left = min<size_t>(w.dataLen, size - w.dataAt) / 2;
  int16_t b[256];
  size_t have = min<size_t>((got - w.dataAt) / 2, left);
  memcpy(b, head + w.dataAt, have * 2);          // at most 234 samples
  for (;;) {
    ampSamples(b, have);
    left -= have;
    if (!left || pressed()) break;               // pressing again stops the answer
    have = in->readBytes((uint8_t *)b, min<size_t>(left * 2, sizeof b)) / 2;
    if (!have) break;
  }
  ampStop();
}

Answer askHelper(size_t n) {
  if (helperUrl.isEmpty() || WiFi.status() != WL_CONNECTED) return NO_HELPER;
  // the 44 bytes before the sound are kept free for the header
  uint8_t *wav = (uint8_t *)sound - 44;
  wavHeader(wav, 16000, n * 2);
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(60000);
  if (!http.begin(helperUrl + "/ask")) return NO_HELPER;
  http.addHeader("Content-Type", "audio/wav");
  http.addHeader("X-Box-Key", helperKey);
  const int code = http.POST(wav, 44 + n * 2);
  Answer a = NO_HELPER;
  if (code == 200 && http.getSize() > 44) {
    light(OFF);
    play(http.getStreamPtr(), http.getSize());
    a = ANSWERED;
  } else if (code == 204) {
    a = NOT_NOW;
  } else {
    Serial.printf("helper: %d\n", code);
  }
  http.end();
  return a;
}

void question() {
  const size_t n = record();
  const float level = loudness(sound, n);
  Serial.printf("%.1f s, loudness %.0f\n", n / 16000.0f, level);
  if (n < 16000 * 6 / 10) return;                // a tap, not a question
  if (level < 20) {
    light(PROBLEM);
    tuneProblem();                               // microphone not connected?
  } else {
    light(THINKING);
    switch (askHelper(n)) {
      case ANSWERED: break;
      case NOT_NOW: tuneNotNow(); break;
      case NO_HELPER:
        if (jarOn && jarSave(n)) { light(SAVED); tuneSaved(); }
        else { light(PROBLEM); tuneProblem(); }
    }
  }
  memset(sound, 0, MAX_SAMPLES * 2);
  light(OFF);
}

// ---- parent's page -----------------------------------------------------------------------

bool parent() {
  if (server.authenticate("parent", pin.c_str())) return true;
  delay(500);
  server.requestAuthentication(DIGEST_AUTH, "Ask Box");
  return false;
}

void startPage() {
  static const char *headers[] = {"X-Ask"};
  server.collectHeaders(headers, 1);
  server.on("/", [] { if (parent()) server.send_P(200, "text/html", PAGE); });
  server.on("/jar", HTTP_GET, [] {
    if (!parent()) return;
    String j = "[";
    File dir = FFat.open("/jar");
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) j += (j.length() > 1 ? "," : "") + String(String(f.name()).toInt());
    server.send(200, "application/json", j + "]");
  });
  server.on("/play", HTTP_GET, [] {
    if (!parent()) return;
    File f = FFat.open("/jar/" + String(server.arg("n").toInt()) + ".wav");
    if (!f) return server.send(404, "text/plain", "Not found");
    server.streamFile(f, "audio/wav");
  });
  server.on("/empty", HTTP_POST, [] {
    if (!parent()) return;
    if (server.header("X-Ask") != "1") return server.send(403, "text/plain", "No");
    int next;
    jarCount(&next);
    for (int i = 1; i < next; i++) FFat.remove("/jar/" + String(i) + ".wav");
    server.send(200, "text/plain", "Deleted.");
  });
  server.begin();
}

// ---- set-up over USB -----------------------------------------------------------------------

String askUser(const char *q) {
  Serial.print(q);
  Serial.print(" ");
  String s;
  for (;;) {
    if (!Serial.available()) { delay(10); continue; }
    const char c = Serial.read();
    if (c == '\n') break;
    if (c != '\r') s += c;
  }
  s.trim();
  Serial.println();
  return s;
}

void usbCommand(String line) {
  line.trim();
  const int sp = line.indexOf(' ');
  const String c = sp < 0 ? line : line.substring(0, sp), v = sp < 0 ? "" : line.substring(sp + 1);
  if (c == "status") {
    Serial.printf("wifi %s, address %s\nhelper %s\nkeep questions for a parent: %s, %d kept\nvolume %d\nparent page: user parent, password %s\nmemory for sound: %s\n",
                  WiFi.status() == WL_CONNECTED ? "connected" : "not connected", WiFi.localIP().toString().c_str(), helperUrl.length() ? helperUrl.c_str() : "not set",
                  jarOn ? "yes" : "no", jarCount(), volume, pin.c_str(), sound ? "ok" : "MISSING, set PSRAM to OPI PSRAM");
  } else if (c == "wifi") {
    prefs.putString("ssid", askUser("Wi-Fi name (empty = make its own Wi-Fi):"));
    prefs.putString("pass", askUser("Wi-Fi password:"));
    Serial.println("Saved. Send \"restart\".");
  } else if (c == "helper") {
    helperUrl = askUser("Helper address, like http://192.168.1.20:8765 :");
    while (helperUrl.endsWith("/")) helperUrl.remove(helperUrl.length() - 1);
    helperKey = askUser("Box key, printed by the helper:");
    prefs.putString("helper", helperUrl);
    prefs.putString("hkey", helperKey);
    Serial.println("Saved.");
  } else if (c == "jar") {
    jarOn = v == "on";
    prefs.putBool("jar", jarOn);
    Serial.println(jarOn ? "When there is no answer, the question is kept on the box for a parent." : "Questions are never kept on the box.");
  } else if (c == "volume") {
    volume = constrain(v.toInt(), 5L, 100L);
    prefs.putInt("vol", volume);
    tuneSaved();
  } else if (c == "restart") {
    ESP.restart();
  } else if (c.length()) {
    Serial.println("status | wifi | helper | jar on | jar off | volume 60 | restart");
  }
}

void setup() {
  pinMode(PIN_AMP_ON, OUTPUT);
  digitalWrite(PIN_AMP_ON, LOW);
  pinMode(PIN_MIC_POWER, INPUT_PULLDOWN);
  for (int p : {PIN_MIC_SCK, PIN_MIC_WS, PIN_MIC_SD}) pinMode(p, INPUT_PULLDOWN);
  light(OFF);
  Serial.begin(115200);
  uint8_t *memory = (uint8_t *)ps_calloc(1, 44 + MAX_SAMPLES * 2);
  if (memory) sound = (int16_t *)(memory + 44);

  prefs.begin("ask", false);
  pin = prefs.getString("pin", "");
  if (pin.length() != 8) {
    pin = String(10000000 + esp_random() % 90000000);
    prefs.putString("pin", pin);
  }
  helperUrl = prefs.getString("helper", "");
  helperKey = prefs.getString("hkey", "");
  jarOn = prefs.getBool("jar", false);
  volume = prefs.getInt("vol", 60);
  if (!FFat.begin(true)) Serial.println("No storage: questions cannot be kept.");
  FFat.mkdir("/jar");

  const String ssid = prefs.getString("ssid", "");
  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("askbox");
    WiFi.begin(ssid.c_str(), prefs.getString("pass", "").c_str());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("AskBox", pin.c_str());
  }
  startPage();
  Serial.printf("\nAsk Box. Parent page: user parent, password %s. Send \"help\" for the commands.\n", pin.c_str());
  if (!sound) Serial.println("No PSRAM found. In the Tools menu set PSRAM to \"OPI PSRAM\".");
}

void loop() {
  server.handleClient();
  if (pressed()) {
    delay(20);
    if (pressed()) {
      if (sound) question();
      else tuneProblem();
      while (pressed()) delay(10);
    }
  }
  static uint32_t lastWifi = 0;
  if (WiFi.getMode() == WIFI_STA && WiFi.status() != WL_CONNECTED && millis() - lastWifi > 30000) {
    lastWifi = millis();
    WiFi.reconnect();
  }
  if (Serial.available()) usbCommand(Serial.readStringUntil('\n'));
  delay(2);
}
