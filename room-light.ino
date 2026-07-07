#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <FastLED.h>

#define DATA_PIN 5
#define LED_TYPE WS2812B
#define COLOR_ORDER GRB

// 編譯時最大支援顆數，實際使用顆數可在外部網頁調整
#define MAX_LEDS 300

// 電源限制，避免全白爆電流
#define POWER_VOLTS 5
#define MAX_MA 3000

#if __has_include("wifi_config.h")
#include "wifi_config.h"
#endif

#ifndef ROOM_LIGHT_WIFI_SSID
#define ROOM_LIGHT_WIFI_SSID ""
#endif

#ifndef ROOM_LIGHT_WIFI_PASS
#define ROOM_LIGHT_WIFI_PASS ""
#endif

#ifndef ROOM_LIGHT_AP_SSID
#define ROOM_LIGHT_AP_SSID "ESP32-WS2812"
#endif

#ifndef ROOM_LIGHT_AP_PASS
#define ROOM_LIGHT_AP_PASS "12345678"
#endif

const char* WIFI_SSID = ROOM_LIGHT_WIFI_SSID;
const char* WIFI_PASS = ROOM_LIGHT_WIFI_PASS;

// Wi-Fi 連不上時會開這個 AP
const char* AP_SSID = ROOM_LIGHT_AP_SSID;
const char* AP_PASS = ROOM_LIGHT_AP_PASS;

const char* CONTROL_PAGE_URL = "https://g.elvismao.com/room-light";

CRGB leds[MAX_LEDS];

WebServer server(80);
Preferences prefs;

String currentMode = "gradient";

uint16_t ledCount = MAX_LEDS;
uint8_t brightness = 120;
uint8_t speedValue = 120;

CRGB pickedColor = CRGB(0, 120, 255);

uint8_t gHue = 0;
unsigned long lastFrameMs = 0;

String colorToHex(const CRGB& c) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
  return String(buf);
}

CRGB parseHexColor(String hex) {
  hex.trim();
  hex.replace("#", "");

  if (hex.length() != 6) {
    return pickedColor;
  }

  long n = strtol(hex.c_str(), nullptr, 16);
  return CRGB((n >> 16) & 0xff, (n >> 8) & 0xff, n & 0xff);
}

uint16_t clampCount(int v) {
  if (v < 1) return 1;
  if (v > MAX_LEDS) return MAX_LEDS;
  return (uint16_t)v;
}

uint8_t clampByte(int v, uint8_t minValue = 1) {
  if (v < minValue) return minValue;
  if (v > 255) return 255;
  return (uint8_t)v;
}

bool isKnownMode(const String& mode) {
  return mode == "off" ||
    mode == "solid" ||
    mode == "gradient" ||
    mode == "slow-gradient" ||
    mode == "lounge" ||
    mode == "motel-neon" ||
    mode == "amber-wave" ||
    mode == "velvet" ||
    mode == "aurora" ||
    mode == "lava-lamp" ||
    mode == "champagne" ||
    mode == "rainbow" ||
    mode == "rave" ||
    mode == "strobe" ||
    mode == "pulse" ||
    mode == "confetti" ||
    mode == "bpm" ||
    mode == "juggle" ||
    mode == "scanner" ||
    mode == "chase" ||
    mode == "comet";
}

CRGB hsvColor(uint8_t hue, uint8_t saturation, uint8_t value) {
  CRGB color;
  hsv2rgb_rainbow(CHSV(hue, saturation, value), color);
  return color;
}

uint8_t pickedHue() {
  CHSV hsv = rgb2hsv_approximate(pickedColor);
  return hsv.hue;
}

uint8_t ledGradientIndex(uint16_t i, uint8_t offset = 0) {
  if (ledCount <= 1) {
    return offset;
  }

  return (uint8_t)(((uint32_t)i * 255 / (ledCount - 1)) + offset);
}

void clearAll() {
  fill_solid(leds, MAX_LEDS, CRGB::Black);
}

void blackOutUnused() {
  for (uint16_t i = ledCount; i < MAX_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
}

void saveSettingsToFlash() {
  prefs.begin("ws2812", false);
  prefs.putUShort("count", ledCount);
  prefs.putUChar("brightness", brightness);
  prefs.putUChar("speed", speedValue);
  prefs.putString("mode", currentMode);
  prefs.putUInt("color", ((uint32_t)pickedColor.r << 16) | ((uint32_t)pickedColor.g << 8) | pickedColor.b);
  prefs.end();
}

void loadSettingsFromFlash() {
  prefs.begin("ws2812", true);
  ledCount = clampCount(prefs.getUShort("count", ledCount));
  brightness = clampByte(prefs.getUChar("brightness", brightness));
  speedValue = clampByte(prefs.getUChar("speed", speedValue));
  currentMode = prefs.getString("mode", currentMode);

  if (!isKnownMode(currentMode)) {
    currentMode = "gradient";
  }

  uint32_t c = prefs.getUInt("color", 0x0078ff);
  pickedColor = CRGB((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
  prefs.end();
}

String getIpString() {
  if (WiFi.status() == WL_CONNECTED) {
    return WiFi.localIP().toString();
  }
  return WiFi.softAPIP().toString();
}

String statusJson() {
  String json = "{";
  json += "\"mode\":\"" + currentMode + "\",";
  json += "\"count\":" + String(ledCount) + ",";
  json += "\"max\":" + String(MAX_LEDS) + ",";
  json += "\"brightness\":" + String(brightness) + ",";
  json += "\"speed\":" + String(speedValue) + ",";
  json += "\"color\":\"" + colorToHex(pickedColor) + "\",";
  json += "\"ip\":\"" + getIpString() + "\",";
  json += "\"controlPage\":\"" + String(CONTROL_PAGE_URL) + "\"";
  json += "}";
  return json;
}

void sendCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
  server.sendHeader("Cache-Control", "no-store");
}

void sendJson(int code, String json) {
  sendCorsHeaders();
  server.send(code, "application/json", json);
}

void handleRoot() {
  String url = String(CONTROL_PAGE_URL) + "?ip=" + getIpString();
  server.sendHeader("Location", url);
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain; charset=utf-8", "Control page: " + url + "\n");
}

void handleOptions() {
  sendCorsHeaders();
  server.send(204, "text/plain", "");
}

void handleStatus() {
  sendJson(200, statusJson());
}

void handleSet() {
  if (server.hasArg("mode")) {
    String nextMode = server.arg("mode");
    if (isKnownMode(nextMode)) {
      currentMode = nextMode;
    }
  }

  if (server.hasArg("count")) {
    ledCount = clampCount(server.arg("count").toInt());
  }

  if (server.hasArg("brightness")) {
    brightness = clampByte(server.arg("brightness").toInt());
  }

  if (server.hasArg("speed")) {
    speedValue = clampByte(server.arg("speed").toInt());
  }

  if (server.hasArg("color")) {
    pickedColor = parseHexColor(server.arg("color"));
  }

  if (server.hasArg("save") && server.arg("save") == "1") {
    saveSettingsToFlash();
  }

  sendJson(200, statusJson());
}

void handleNotFound() {
  if (server.method() == HTTP_OPTIONS) {
    handleOptions();
    return;
  }

  sendJson(404, "{\"error\":\"not_found\"}");
}

void renderOff() {
  clearAll();
}

void renderSolid() {
  fill_solid(leds, ledCount, pickedColor);
}

void renderGradient() {
  uint8_t base = pickedHue();
  CRGBPalette16 palette = CRGBPalette16(
    hsvColor(base + 128, 210, 56),
    pickedColor,
    hsvColor(base + 24, 190, 230),
    hsvColor(base + 176, 170, 96)
  );

  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = ColorFromPalette(palette, ledGradientIndex(i), 255, LINEARBLEND);
  }
}

void renderSlowGradient() {
  uint8_t base = pickedHue();
  CRGBPalette16 palette = CRGBPalette16(
    hsvColor(base + 144, 210, 48),
    pickedColor,
    CRGB(255, 128, 48),
    hsvColor(base + 72, 170, 140)
  );

  uint8_t offset = gHue / 5;
  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = ColorFromPalette(palette, ledGradientIndex(i, offset), 245, LINEARBLEND);
  }
}

void renderLounge() {
  CRGBPalette16 palette = CRGBPalette16(
    CRGB(10, 4, 8),
    pickedColor,
    CRGB(255, 106, 34),
    CRGB(42, 6, 70)
  );

  uint8_t bpm = map(speedValue, 1, 255, 4, 24);
  uint8_t offset = gHue / 8;

  for (uint16_t i = 0; i < ledCount; i++) {
    uint8_t level = beatsin8(bpm, 170, 255, 0, i * 3);
    leds[i] = ColorFromPalette(palette, ledGradientIndex(i, offset), level, LINEARBLEND);
  }
}

void renderMotelNeon() {
  uint8_t drift = gHue / 3;

  for (uint16_t i = 0; i < ledCount; i++) {
    uint8_t waveA = sin8(i * 9 + drift);
    uint8_t waveB = sin8(i * 5 - drift * 2);
    CRGB a = blend(CRGB(255, 35, 126), CRGB(24, 216, 255), waveA);
    CRGB b = blend(CRGB(86, 38, 255), CRGB(255, 142, 35), waveB);
    CRGB c = blend(a, b, 92);
    c.nscale8_video(beatsin8(map(speedValue, 1, 255, 5, 30), 150, 255, 0, i * 6));
    leds[i] = c;
  }
}

void renderAmberWave() {
  uint8_t phase = gHue / 3;

  for (uint16_t i = 0; i < ledCount; i++) {
    uint8_t wave = sin8(ledGradientIndex(i, phase));
    CRGB color = blend(CRGB(54, 12, 0), CRGB(255, 176, 58), wave);
    color.nscale8_video(176 + scale8(wave, 79));
    leds[i] = color;
  }
}

void renderVelvet() {
  CRGBPalette16 palette = CRGBPalette16(
    CRGB(16, 0, 18),
    CRGB(92, 8, 52),
    CRGB(160, 24, 60),
    CRGB(20, 4, 42)
  );

  uint8_t offset = gHue / 10;
  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = ColorFromPalette(palette, ledGradientIndex(i, offset), 225, LINEARBLEND);
  }

  if (random8() < map(speedValue, 1, 255, 2, 24)) {
    leds[random16(ledCount)] += CRGB(80, 24, 38);
  }
}

void renderAurora() {
  CRGBPalette16 palette = CRGBPalette16(
    CRGB(0, 24, 36),
    CRGB(0, 184, 150),
    CRGB(64, 72, 255),
    CRGB(255, 96, 180)
  );

  uint16_t drift = millis() / map(speedValue, 1, 255, 48, 8);
  for (uint16_t i = 0; i < ledCount; i++) {
    uint8_t noise = inoise8(i * 18, drift);
    uint8_t index = noise + ledGradientIndex(i, gHue / 5);
    leds[i] = ColorFromPalette(palette, index, 215, LINEARBLEND);
  }
}

void renderLavaLamp() {
  uint16_t drift = millis() / map(speedValue, 1, 255, 84, 12);

  for (uint16_t i = 0; i < ledCount; i++) {
    uint8_t noise = inoise8(i * 22, drift);
    CRGB color = ColorFromPalette(LavaColors_p, noise, 230, LINEARBLEND);
    color.nscale8_video(210);
    leds[i] = color;
  }
}

void renderChampagne() {
  for (uint16_t i = 0; i < ledCount; i++) {
    uint8_t index = ledGradientIndex(i, gHue / 12);
    uint8_t wave = sin8(index);
    CRGB color = blend(CRGB(38, 18, 2), CRGB(255, 205, 112), wave);
    color.nscale8_video(170 + scale8(wave, 70));
    leds[i] = color;
  }

  if (random8() < map(speedValue, 1, 255, 6, 48)) {
    leds[random16(ledCount)] += CRGB(255, 236, 190);
  }
}

void renderRainbow() {
  fill_rainbow(leds, ledCount, gHue, 7);
}

void renderConfetti() {
  fadeToBlackBy(leds, ledCount, 18);

  uint8_t chance = map(speedValue, 1, 255, 20, 130);
  if (random8() < chance) {
    uint16_t pos = random16(ledCount);
    leds[pos] += CHSV(gHue + random8(64), 200, 255);
  }
}

void renderBpm() {
  uint8_t bpm = map(speedValue, 1, 255, 10, 120);
  uint8_t beat = beatsin8(bpm, 64, 255);

  CRGBPalette16 palette = PartyColors_p;

  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = ColorFromPalette(palette, gHue + (i * 2), beat - gHue + (i * 10));
  }
}

void renderJuggle() {
  fadeToBlackBy(leds, ledCount, 25);

  uint8_t bpm = map(speedValue, 1, 255, 8, 80);
  uint8_t dothue = 0;

  for (uint8_t i = 0; i < 8; i++) {
    uint16_t pos = beatsin16(i + bpm, 0, ledCount - 1);
    leds[pos] |= CHSV(dothue, 220, 255);
    dothue += 32;
  }
}

void renderScanner() {
  fadeToBlackBy(leds, ledCount, 35);

  uint8_t bpm = map(speedValue, 1, 255, 8, 90);
  uint16_t pos = beatsin16(bpm, 0, ledCount - 1);

  leds[pos] += CHSV(gHue, 255, 255);

  if (pos > 0) leds[pos - 1] += CHSV(gHue + 20, 255, 160);
  if (pos + 1 < ledCount) leds[pos + 1] += CHSV(gHue + 20, 255, 160);
}

void renderChase() {
  clearAll();

  uint8_t spacing = 10;
  uint8_t width = 3;
  uint8_t offset = gHue / 3;

  for (uint16_t i = 0; i < ledCount; i++) {
    if (((i + offset) % spacing) < width) {
      leds[i] = CHSV(gHue + i * 4, 255, 255);
    }
  }
}

void renderComet() {
  fadeToBlackBy(leds, ledCount, 32);

  static uint16_t pos = 0;
  static int8_t dir = 1;

  if (pos >= ledCount) {
    pos = ledCount - 1;
  }

  uint8_t stepChance = map(speedValue, 1, 255, 40, 255);

  if (random8() < stepChance) {
    if (dir > 0) {
      pos++;
      if (pos >= ledCount - 1) {
        pos = ledCount - 1;
        dir = -1;
      }
    } else {
      if (pos > 0) pos--;
      else dir = 1;
    }
  }

  leds[pos] += CHSV(gHue, 255, 255);
}

void renderPulse() {
  uint8_t bpm = map(speedValue, 1, 255, 5, 80);
  uint8_t pulse = beatsin8(bpm, 10, 255);

  for (uint16_t i = 0; i < ledCount; i++) {
    leds[i] = pickedColor;
    leds[i].nscale8_video(pulse);
  }
}

void renderStrobe() {
  uint16_t period = map(speedValue, 1, 255, 900, 45);
  uint16_t onTime = min<uint16_t>(period / 5, 45);

  bool on = (millis() % period) < onTime;

  if (on) {
    fill_solid(leds, ledCount, CRGB::White);
  } else {
    clearAll();
  }
}

void renderRave() {
  fill_rainbow(leds, ledCount, gHue, 12);

  uint8_t sparkleChance = map(speedValue, 1, 255, 20, 160);

  if (random8() < sparkleChance) {
    uint16_t pos = random16(ledCount);
    leds[pos] = CRGB::White;
  }

  if (random8() < 18) {
    uint16_t burst = random16(ledCount);
    for (int8_t i = -2; i <= 2; i++) {
      int p = burst + i;
      if (p >= 0 && p < ledCount) {
        leds[p] = CHSV(gHue + random8(80), 255, 255);
      }
    }
  }
}

void renderCurrentMode() {
  if (currentMode == "off") {
    renderOff();
  } else if (currentMode == "solid") {
    renderSolid();
  } else if (currentMode == "gradient") {
    renderGradient();
  } else if (currentMode == "slow-gradient") {
    renderSlowGradient();
  } else if (currentMode == "lounge") {
    renderLounge();
  } else if (currentMode == "motel-neon") {
    renderMotelNeon();
  } else if (currentMode == "amber-wave") {
    renderAmberWave();
  } else if (currentMode == "velvet") {
    renderVelvet();
  } else if (currentMode == "aurora") {
    renderAurora();
  } else if (currentMode == "lava-lamp") {
    renderLavaLamp();
  } else if (currentMode == "champagne") {
    renderChampagne();
  } else if (currentMode == "rainbow") {
    renderRainbow();
  } else if (currentMode == "rave") {
    renderRave();
  } else if (currentMode == "strobe") {
    renderStrobe();
  } else if (currentMode == "pulse") {
    renderPulse();
  } else if (currentMode == "confetti") {
    renderConfetti();
  } else if (currentMode == "bpm") {
    renderBpm();
  } else if (currentMode == "juggle") {
    renderJuggle();
  } else if (currentMode == "scanner") {
    renderScanner();
  } else if (currentMode == "chase") {
    renderChase();
  } else if (currentMode == "comet") {
    renderComet();
  } else {
    renderGradient();
  }
}

void updateLeds() {
  uint16_t frameInterval = map(speedValue, 1, 255, 80, 5);

  if (millis() - lastFrameMs < frameInterval) {
    return;
  }

  lastFrameMs = millis();

  FastLED.setBrightness(brightness);
  renderCurrentMode();
  blackOutUnused();
  FastLED.show();

  uint8_t hueStep = map(speedValue, 1, 255, 1, 8);
  gHue += hueStep;
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);

  if (strlen(WIFI_SSID) > 0) {
    Serial.println();
    Serial.print("Connecting to WiFi: ");
    Serial.println(WIFI_SSID);

    WiFi.begin(WIFI_SSID, WIFI_PASS);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
      delay(250);
      Serial.print(".");
    }

    Serial.println();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected.");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi failed. Starting AP mode.");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);

    Serial.print("AP SSID: ");
    Serial.println(AP_SSID);
    Serial.print("AP PASS: ");
    Serial.println(AP_PASS);
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
  }

  Serial.println("HTTP server listening on 0.0.0.0:80");
}

void setupServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/", HTTP_OPTIONS, handleOptions);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/status", HTTP_OPTIONS, handleOptions);
  server.on("/api/set", HTTP_GET, handleSet);
  server.on("/api/set", HTTP_OPTIONS, handleOptions);
  server.onNotFound(handleNotFound);

  server.begin();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  loadSettingsFromFlash();

  FastLED.addLeds<LED_TYPE, DATA_PIN, COLOR_ORDER>(leds, MAX_LEDS);
  FastLED.setCorrection(TypicalLEDStrip);
  FastLED.setMaxPowerInVoltsAndMilliamps(POWER_VOLTS, MAX_MA);
  FastLED.setBrightness(brightness);

  clearAll();
  FastLED.show();

  connectWiFi();
  setupServer();
}

void loop() {
  server.handleClient();
  updateLeds();
}
