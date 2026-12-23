/*
  Ask Box: a child holds the button, asks a question, and hears an answer.
  Board: the small purple ESP32-S3 voice board marked XH-S3E-AI_V1.0, with its speaker plugged in.
  Pick "ESP32S3 Dev Module". Core: esp32 by Espressif, version 2.0.17. No extra libraries.
  Tools menu: USB CDC On Boot "Enabled", Flash Size 16MB, PSRAM "OPI PSRAM", Partition "16M Flash (3MB APP/9.9MB FATFS)".
  MIT licence. Compiled, and the sound code is tested. NOT YET TESTED ON A REAL BOARD.

  The answers come from the helper program on a computer at home (see ../../helper).
  This box holds no AI key and never talks to the internet.
*/
#include <FFat.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <driver/i2s.h>
#include <esp_random.h>
#include <initializer_list>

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

// Red: it listens. Blue: it thinks. Green: kept for a parent. Orange: something is wrong.
enum Light { OFF, LISTENING, THINKING, SAVED, PROBLEM };
void light(Light l) {
  static const uint8_t c[][3] = {{0, 0, 0}, {40, 0, 0}, {0, 0, 24}, {0, 20, 0}, {24, 6, 0}};
  const uint8_t r = c[l][LIGHT_RED_AND_GREEN_SWAPPED ? 1 : 0], g = c[l][LIGHT_RED_AND_GREEN_SWAPPED ? 0 : 1];
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(PIN_RGB, r, g, c[l][2]);
#else
  neopixelWrite(PIN_RGB, r, g, c[l][2]);
#endif
}

bool pressed() { return digitalRead(BTN_TALK) == LOW; }

// ---- loudspeaker -------------------------------------------------------------------

void ampWrite(const int16_t *pairs, size_t bytes) {
  size_t done = 0;
  i2s_write(I2S_NUM_0, pairs, bytes, &done, portMAX_DELAY);
}

bool ampStart(uint32_t rate) {
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  c.sample_rate = rate;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.dma_buf_count = 8;
  c.dma_buf_len = 256;
  c.tx_desc_auto_clear = true;                   // silence, not a buzz, when the sound comes in slowly
  if (i2s_driver_install(I2S_NUM_0, &c, 0, nullptr) != ESP_OK) return false;
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = AMP_BCLK;
  p.ws_io_num = AMP_LRC;
  p.data_out_num = AMP_DIN;
  p.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(I2S_NUM_0, &p) != ESP_OK) {
    i2s_driver_uninstall(I2S_NUM_0);
    return false;
  }
  digitalWrite(AMP_ON, HIGH);
  return true;
}

void ampStop() {
  int16_t quiet[256] = {};
  for (int i = 0; i < 16; i++) ampWrite(quiet, sizeof quiet);
  digitalWrite(AMP_ON, LOW);
  i2s_driver_uninstall(I2S_NUM_0);
}

void ampSamples(const int16_t *s, size_t n) {   // mono in, both sides out
  int16_t two[256];
  while (n) {
    const size_t k = n < 128 ? n : 128;
    for (size_t i = 0; i < k; i++) two[2 * i] = two[2 * i + 1] = (int16_t)((int32_t)s[i] * volume / 100);
    ampWrite(two, k * 4);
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

// Records while the button is held. The microphone on this board always has power: the button cannot cut it.
// What this program does instead: the microphone gets its clock only inside this function, and the light is red
// for exactly that time. With no clock, a microphone of this kind sleeps and sends nothing.
size_t record() {
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = 48000;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;   // both sides. The microphone speaks on one of them
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.dma_buf_count = 8;
  c.dma_buf_len = 240;
  if (i2s_driver_install(I2S_NUM_1, &c, 0, nullptr) != ESP_OK) return 0;
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = MIC_SCK;
  p.ws_io_num = MIC_WS;
  p.data_out_num = I2S_PIN_NO_CHANGE;
  p.data_in_num = MIC_SD;
  i2s_set_pin(I2S_NUM_1, &p);
  light(LISTENING);
  MicFilter filter;
  size_t n = 0;
  static int32_t raw[480];                       // 240 pairs: one side, then the other
  int skip = 48000 / 10;                         // the microphone needs 85 ms to wake up
  uint64_t moved[2] = {0, 0};                    // while it wakes up we look which side changes: that one has the microphone
  int32_t last[2] = {0, 0};
  int side = 0;
  while (pressed() && n < MAX_SAMPLES) {
    size_t bytes = 0;
    i2s_read(I2S_NUM_1, raw, sizeof raw, &bytes, pdMS_TO_TICKS(100));
    const size_t pairs = bytes / 8;
    for (size_t i = 0; i < pairs && n < MAX_SAMPLES; i++) {
      if (skip > 0) {
        for (int k = 0; k < 2; k++) {
          const int32_t now = raw[2 * i + k] >> 8, d = now - last[k];
          moved[k] += d < 0 ? (uint32_t)(-(int64_t)d) : (uint32_t)d;
          last[k] = now;
        }
        if (--skip == 0) side = moved[1] > moved[0] ? 1 : 0;
        continue;
      }
      if (filter.push(raw[2 * i + side], &sound[n])) n++;
    }
  }
  i2s_driver_uninstall(I2S_NUM_1);
  for (int pin : {MIC_SCK, MIC_WS, MIC_SD}) pinMode(pin, INPUT_PULLDOWN);   // no clock: the microphone sleeps
  light(OFF);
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
    tuneProblem();                               // nothing came from the microphone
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
  } else if (c == "sound") {
    tuneSaved();                                 // three notes: the speaker is plugged in and works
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
    Serial.println("status | sound | wifi | helper | jar on | jar off | volume 60 | restart");
  }
}

void setup() {
  pinMode(AMP_ON, OUTPUT);
  digitalWrite(AMP_ON, LOW);
  for (int p : {BTN_TALK, BTN_LOUDER, BTN_QUIETER}) pinMode(p, INPUT_PULLUP);
  for (int p : {MIC_SCK, MIC_WS, MIC_SD}) pinMode(p, INPUT_PULLDOWN);
  light(OFF);
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  Serial.setTxTimeoutMs(0);                      // on a charger there is no computer to wait for
#endif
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

// The two small buttons on the edge: louder and quieter, in steps of ten. One short note shows the new loudness.
void louder(int pin, int step) {
  if (digitalRead(pin) != LOW) return;
  volume = constrain(volume + step, 10, 100);
  prefs.putInt("vol", volume);
  tune({660});
  while (digitalRead(pin) == LOW) delay(10);
}

void loop() {
  server.handleClient();
  louder(BTN_LOUDER, 10);
  louder(BTN_QUIETER, -10);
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
